#include "Renderer/OpenGL/CutOutMipmaps.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace Abomination::Renderer
{
    namespace
    {
        constexpr std::uint8_t Cutoff = 128;

        // An image of width x height, empty (transparent black) but for a vertical line one texel wide at column lineX,
        // opaque and green.
        Core::Image MakeLine(int width, int height, int lineX)
        {
            Core::Image image{width, height, std::vector<std::uint8_t>(static_cast<std::size_t>(width * height) * 4, 0)};
            for (int y = 0; y < height; ++y)
            {
                const std::size_t at = (static_cast<std::size_t>(y * width + lineX)) * 4;
                image.pixels[at + 1] = 200;
                image.pixels[at + 3] = 255;
            }
            return image;
        }
    }

    TEST(CutOutMipmaps, CoverageIsTheShareOfKeptTexels)
    {
        const Core::Image image = MakeLine(8, 8, 3);

        EXPECT_DOUBLE_EQ(CalculateAlphaCoverage(image.pixels, Cutoff), 1.0 / 8.0);
    }

    TEST(CutOutMipmaps, EveryLevelDownToOneTexel)
    {
        const std::vector<MipmapLevel> levels = MakeCutOutMipmaps(MakeLine(16, 4, 3), false, Cutoff);

        // 8 x 2, 4 x 1, 2 x 1, 1 x 1.
        ASSERT_EQ(levels.size(), 4u);
        EXPECT_EQ(levels[0].width, 8);
        EXPECT_EQ(levels[0].height, 2);
        EXPECT_EQ(levels[3].width, 1);
        EXPECT_EQ(levels[3].height, 1);
    }

    TEST(CutOutMipmaps, AThinLineStaysOnTheNextLevel)
    {
        // A plain average halves the alpha of the line with every level (a block of 2 x 2 holds one column of it): on
        // the second level 64, below the cutoff, and the line is gone. Scaled, it stays: one column of 8, then of 4 (a
        // line cannot be thinner than a texel).
        const Core::Image image = MakeLine(16, 16, 3);
        const std::vector<MipmapLevel> levels = MakeCutOutMipmaps(image, false, Cutoff);

        EXPECT_DOUBLE_EQ(CalculateAlphaCoverage(levels[0].pixels, Cutoff), 1.0 / 8.0);
        EXPECT_DOUBLE_EQ(CalculateAlphaCoverage(levels[1].pixels, Cutoff), 1.0 / 4.0);
    }

    TEST(CutOutMipmaps, EmptyTexelsTakeTheColorOfTheirNeighbours)
    {
        // The line at column 0: its neighbours are column 1 and, as the texture repeats, column 7.
        Core::Image image = MakeLine(8, 2, 0);
        FillEmptyTexels(image.pixels, image.width, image.height);

        const auto getGreen = [&image](std::size_t x) { return image.pixels[x * 4 + 1]; };
        const auto getAlpha = [&image](std::size_t x) { return image.pixels[x * 4 + 3]; };
        EXPECT_EQ(getGreen(0), 200);
        EXPECT_EQ(getGreen(1), 200);
        EXPECT_EQ(getGreen(7), 200);
        // Still empty, and nothing seen is next to column 3.
        EXPECT_EQ(getAlpha(1), 0);
        EXPECT_EQ(getAlpha(7), 0);
        EXPECT_EQ(getGreen(3), 0);
    }

    TEST(CutOutMipmaps, EmptyTexelsDoNotDarkenTheColor)
    {
        const std::vector<MipmapLevel> levels = MakeCutOutMipmaps(MakeLine(16, 16, 3), true, Cutoff);

        // The texel of the line on the next level is as green as the line, not darkened by the black around it.
        const std::size_t at = 1 * 4;
        EXPECT_EQ(levels[0].pixels[at + 1], 200);
        EXPECT_EQ(levels[0].pixels[at + 0], 0);
    }

    TEST(CutOutMipmaps, ScalingMatchesTheCoverage)
    {
        // Four texels of alpha 40, 80, 120, 160: half of them reach the cutoff after scaling to a coverage of 0.5.
        std::vector<std::uint8_t> pixels{0, 0, 0, 40, 0, 0, 0, 80, 0, 0, 0, 120, 0, 0, 0, 160};

        ScaleAlphaToCoverage(pixels, 0.5, Cutoff);

        EXPECT_DOUBLE_EQ(CalculateAlphaCoverage(pixels, Cutoff), 0.5);
        EXPECT_LT(pixels[7], Cutoff);
        EXPECT_GE(pixels[11], Cutoff);
    }
}
