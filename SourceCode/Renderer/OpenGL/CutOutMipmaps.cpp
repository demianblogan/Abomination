#include "Renderer/OpenGL/CutOutMipmaps.h"

#include "Renderer/ColorSpace.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>

namespace Abomination::Renderer
{
    namespace
    {
        constexpr std::size_t Channels = static_cast<std::size_t>(Core::ImageChannelCount);

        // The share of the texels that reach cutoff once their alpha is multiplied by scale.
        double CalculateScaledCoverage(std::span<const std::uint8_t> pixels, double scale, std::uint8_t cutoff)
        {
            std::size_t kept = 0;
            for (std::size_t index = 3; index < pixels.size(); index += Channels)
                if (std::min(255.0, pixels[index] * scale) >= cutoff)
                    ++kept;
            return pixels.empty() ? 0.0 : static_cast<double>(kept) / static_cast<double>(pixels.size() / Channels);
        }

        // The next level: every texel the average of a 2 x 2 block of the level before (a block cut by an odd edge takes
        // what it has). The colors weighted by alpha: an empty texel adds nothing to the color, only to the alpha.
        MipmapLevel MakeHalf(const MipmapLevel& source, bool isSRGB)
        {
            MipmapLevel half;
            half.width = std::max(1, source.width / 2);
            half.height = std::max(1, source.height / 2);
            half.pixels.resize(static_cast<std::size_t>(half.width) * static_cast<std::size_t>(half.height) * Channels);
            for (int y = 0; y < half.height; ++y)
                for (int x = 0; x < half.width; ++x)
                {
                    double color[3] = {0.0, 0.0, 0.0};
                    double plainColor[3] = {0.0, 0.0, 0.0};
                    double alphaSum = 0.0;
                    int count = 0;
                    for (int dy = 0; dy < 2; ++dy)
                        for (int dx = 0; dx < 2; ++dx)
                        {
                            const int sourceX = std::min(x * 2 + dx, source.width - 1);
                            const int sourceY = std::min(y * 2 + dy, source.height - 1);
                            const std::size_t at =
                                (static_cast<std::size_t>(sourceY) * static_cast<std::size_t>(source.width) +
                                 static_cast<std::size_t>(sourceX)) * Channels;
                            const double alpha = source.pixels[at + 3] / 255.0;
                            for (std::size_t channel = 0; channel < 3; ++channel)
                            {
                                const float value = source.pixels[at + channel] / 255.0f;
                                const double linear = isSRGB ? ConvertSRGBToLinear(value) : value;
                                color[channel] += linear * alpha;
                                plainColor[channel] += linear;
                            }
                            alphaSum += alpha;
                            ++count;
                        }

                    const std::size_t at =
                        (static_cast<std::size_t>(y) * static_cast<std::size_t>(half.width) + static_cast<std::size_t>(x)) *
                        Channels;
                    for (std::size_t channel = 0; channel < 3; ++channel)
                    {
                        // A block with nothing seen keeps the plain average (it is thrown away anyway).
                        const double linear = alphaSum > 0.0 ? color[channel] / alphaSum : plainColor[channel] / count;
                        const double value = isSRGB ? ConvertLinearToSRGB(static_cast<float>(linear)) : linear;
                        half.pixels[at + channel] = static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0, 1.0) * 255.0));
                    }
                    half.pixels[at + 3] = static_cast<std::uint8_t>(std::lround(alphaSum / count * 255.0));
                }
            return half;
        }
    }

    double CalculateAlphaCoverage(std::span<const std::uint8_t> pixels, std::uint8_t cutoff)
    {
        return CalculateScaledCoverage(pixels, 1.0, cutoff);
    }

    void ScaleAlphaToCoverage(std::span<std::uint8_t> pixels, double coverage, std::uint8_t cutoff)
    {
        // The coverage only grows with the scale, so the scale is found by halving its range: 20 halvings of 0..64 are
        // closer than any alpha byte can tell.
        double low = 0.0;
        double high = 64.0;
        for (int step = 0; step < 20; ++step)
        {
            const double middle = (low + high) / 2.0;
            if (CalculateScaledCoverage(pixels, middle, cutoff) < coverage)
                low = middle;
            else
                high = middle;
        }
        // The two ends of the last range: the one whose coverage is nearer.
        const double scale = std::abs(CalculateScaledCoverage(pixels, low, cutoff) - coverage) <
                                     std::abs(CalculateScaledCoverage(pixels, high, cutoff) - coverage)
                                 ? low
                                 : high;
        for (std::size_t index = 3; index < pixels.size(); index += Channels)
            pixels[index] = static_cast<std::uint8_t>(std::lround(std::min(255.0, pixels[index] * scale)));
    }

    std::vector<MipmapLevel> MakeCutOutMipmaps(const Core::Image& image, bool isSRGB, std::uint8_t cutoff)
    {
        assert(image.width > 0 && image.height > 0);
        const double coverage = CalculateAlphaCoverage(image.pixels, cutoff);

        std::vector<MipmapLevel> levels;
        MipmapLevel previous{image.width, image.height, image.pixels};
        while (previous.width > 1 || previous.height > 1)
        {
            // Each level from the one before as it was averaged, before its alpha was scaled: scaled alpha would push
            // the next one further up with every level.
            MipmapLevel averaged = MakeHalf(previous, isSRGB);
            MipmapLevel scaled = averaged;
            ScaleAlphaToCoverage(scaled.pixels, coverage, cutoff);
            levels.push_back(std::move(scaled));
            previous = std::move(averaged);
        }
        return levels;
    }

    void FillEmptyTexels(std::span<std::uint8_t> pixels, int width, int height)
    {
        assert(width > 0 && height > 0);
        assert(pixels.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * Channels);
        const auto findTexel = [width, height](int x, int y)
        {
            // One step past an edge is the opposite edge.
            const auto column = static_cast<std::size_t>((x + width) % width);
            const auto row = static_cast<std::size_t>((y + height) % height);
            return (row * static_cast<std::size_t>(width) + column) * Channels;
        };

        // In place: only texels of alpha 0 are written, and only the others are read.
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
            {
                const std::size_t at = findTexel(x, y);
                if (pixels[at + 3] != 0)
                    continue;

                int color[3] = {0, 0, 0};
                int alphaSum = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        const std::size_t neighbour = findTexel(x + dx, y + dy);
                        const int alpha = pixels[neighbour + 3];
                        for (std::size_t channel = 0; channel < 3; ++channel)
                            color[channel] += pixels[neighbour + channel] * alpha;
                        alphaSum += alpha;
                    }
                if (alphaSum == 0)
                    continue;
                for (std::size_t channel = 0; channel < 3; ++channel)
                    pixels[at + channel] = static_cast<std::uint8_t>(color[channel] / alphaSum);
            }
    }
}
