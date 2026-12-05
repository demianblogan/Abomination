#include "Baking/LightmapFile.h"

#include "Core/Files/FileSystem.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

#include <glm/vector_relational.hpp>

namespace Abomination::Baking
{
    namespace
    {
        // "ALMP" read as a little-endian number: the first bytes of every lightmap file.
        constexpr std::uint32_t FileMagic = 0x504D4C41u;

        // Raised when the layout of the file or what the baker computes changes: old files are then baked again.
        constexpr std::uint32_t FileVersion = 4;

        // RGB9E5 (the numbers of the OpenGL extension EXT_texture_shared_exponent): 9 bits of every channel, an exponent
        // stored with a bias of 15 (so 0..31 means 2^-15..2^16), and the largest value it holds, 511/512 * 2^16.
        constexpr int MantissaBits = 9;
        constexpr int ExponentBias = 15;
        constexpr int MaximumExponent = 31;
        constexpr float LargestValue = 511.0f / 512.0f * 65536.0f;

        // The header of a file: what it is, its version, the map it belongs to and how many faces follow. Every face is
        // then its width and height (two numbers of 4 bytes) and its luxels, row by row, 4 bytes each.
        struct FileHeader
        {
            std::uint32_t magic = FileMagic;
            std::uint32_t version = FileVersion;
            std::uint64_t signature = 0;
            std::uint32_t faceCount = 0;
            std::uint32_t reserved = 0;
        };
        static_assert(sizeof(FileHeader) == 24);

        // After the faces, the grid of probes (see LightProbeGrid), then its probes one after another, 13 floats each.
        struct ProbeGridHeader
        {
            float origin[3] = {0.0f, 0.0f, 0.0f};
            float spacing = 1.0f;
            std::int32_t size[3] = {0, 0, 0};
        };
        static_assert(sizeof(ProbeGridHeader) == 28);
        static_assert(sizeof(LightProbe) == 13 * sizeof(float));

        // A grid larger than this on a side is taken for a broken file (a billion probes would not fit in memory).
        constexpr int LargestProbeGridSide = 1024;

        // Copies a value out of the bytes of a file at offset (moved past it); false if the file ends before it.
        template <typename Value>
        bool ReadValue(std::span<const std::byte> bytes, std::size_t& offset, Value& value)
        {
            if (offset + sizeof(Value) > bytes.size())
                return false;
            std::memcpy(&value, bytes.data() + offset, sizeof(Value));
            offset += sizeof(Value);
            return true;
        }
    }

    std::uint32_t PackRGB9E5(const glm::vec3& color)
    {
        const float red = std::clamp(color.r, 0.0f, LargestValue);
        const float green = std::clamp(color.g, 0.0f, LargestValue);
        const float blue = std::clamp(color.b, 0.0f, LargestValue);
        const float largest = std::max({red, green, blue});
        if (largest <= 0.0f)
            return 0;

        // The shared exponent: the one that fits the largest channel into 9 bits. A channel is stored as
        // round(value / 2^(exponent - bias - 9)); if the largest rounds up to 512, one bit too many, the exponent grows.
        int exponent = std::max(-ExponentBias - 1, static_cast<int>(std::floor(std::log2(largest)))) + 1 + ExponentBias;
        const auto scaleOf = [](int value) { return std::ldexp(1.0f, value - ExponentBias - MantissaBits); };
        if (static_cast<int>(std::floor(largest / scaleOf(exponent) + 0.5f)) == 1 << MantissaBits)
            ++exponent;
        exponent = std::min(exponent, MaximumExponent);

        const float scale = scaleOf(exponent);
        const auto toBits = [scale](float value)
        {
            return static_cast<std::uint32_t>(std::min(std::floor(value / scale + 0.5f), 511.0f));
        };
        return toBits(red) | toBits(green) << 9 | toBits(blue) << 18 | static_cast<std::uint32_t>(exponent) << 27;
    }

    glm::vec3 UnpackRGB9E5(std::uint32_t packed)
    {
        const float scale = std::ldexp(1.0f, static_cast<int>(packed >> 27) - ExponentBias - MantissaBits);
        return glm::vec3(static_cast<float>(packed & 0x1FFu), static_cast<float>(packed >> 9 & 0x1FFu),
                         static_cast<float>(packed >> 18 & 0x1FFu)) * scale;
    }

    std::vector<std::uint32_t> PackLightmap(const World::LightmapAtlas& atlas,
                                            std::span<const std::vector<glm::vec3>> faceLuxels)
    {
        std::vector<std::uint32_t> texels(static_cast<std::size_t>(World::LightmapAtlasSize) * World::LightmapAtlasSize, 0);
        for (std::size_t index = 0; index < atlas.faces.size() && index < faceLuxels.size(); ++index)
        {
            const World::LightmapFace& face = atlas.faces[index];
            const std::vector<glm::vec3>& luxels = faceLuxels[index];
            if (luxels.size() != static_cast<std::size_t>(face.size.x) * static_cast<std::size_t>(face.size.y))
                continue;
            for (int y = 0; y < face.size.y; ++y)
                for (int x = 0; x < face.size.x; ++x)
                    texels[static_cast<std::size_t>(face.position.y + y) * World::LightmapAtlasSize + face.position.x + x] =
                        PackRGB9E5(luxels[static_cast<std::size_t>(y) * face.size.x + x]);
        }
        return texels;
    }

    std::uint64_t CalculateLightmapSignature(std::span<const std::byte> mapFileBytes, const Renderer::Sun& sun)
    {
        // FNV-1a: for every byte, mix it in and multiply by a large prime; any changed byte changes the result.
        std::uint64_t hash = 14695981039346656037ull;
        const auto mix = [&hash](std::uint8_t byte)
        {
            hash ^= byte;
            hash *= 1099511628211ull;
        };
        for (const std::byte byte : mapFileBytes)
            mix(static_cast<std::uint8_t>(byte));
        const float sunValues[11] = {sun.towardsSun.x, sun.towardsSun.y, sun.towardsSun.z, sun.color.r,
                                     sun.color.g,      sun.color.b,      sun.intensity,    sun.skyColor.r,
                                     sun.skyColor.g,   sun.skyColor.b,   sun.skyIntensity};
        for (const std::byte byte : std::as_bytes(std::span(sunValues)))
            mix(static_cast<std::uint8_t>(byte));
        for (int shift = 0; shift < 32; shift += 8)
            mix(static_cast<std::uint8_t>(FileVersion >> shift));
        return hash;
    }

    std::filesystem::path GetLightmapPath(const std::filesystem::path& mapPath)
    {
        return std::filesystem::path(mapPath).replace_extension(".lightmap");
    }

    std::expected<void, std::string> SaveLightmap(const std::filesystem::path& path, const World::LightmapAtlas& atlas,
                                                  std::span<const std::uint32_t> texels, const LightProbeGrid& probes,
                                                  std::uint64_t signature)
    {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file)
            return std::unexpected("Cannot write " + Core::ToUTF8String(path));

        const FileHeader header{.signature = signature, .faceCount = static_cast<std::uint32_t>(atlas.faces.size())};
        file.write(reinterpret_cast<const char*>(&header), sizeof(header));

        for (const World::LightmapFace& face : atlas.faces)
        {
            const std::uint32_t size[2] = {static_cast<std::uint32_t>(face.size.x), static_cast<std::uint32_t>(face.size.y)};
            file.write(reinterpret_cast<const char*>(size), sizeof(size));
            for (int y = 0; y < face.size.y; ++y)
            {
                const std::size_t start = static_cast<std::size_t>(face.position.y + y) * World::LightmapAtlasSize +
                                          static_cast<std::size_t>(face.position.x);
                file.write(reinterpret_cast<const char*>(texels.data() + start),
                           static_cast<std::streamsize>(face.size.x * sizeof(std::uint32_t)));
            }
        }

        const ProbeGridHeader grid{.origin = {probes.origin.x, probes.origin.y, probes.origin.z},
                                   .spacing = probes.spacing,
                                   .size = {probes.size.x, probes.size.y, probes.size.z}};
        file.write(reinterpret_cast<const char*>(&grid), sizeof(grid));
        file.write(reinterpret_cast<const char*>(probes.probes.data()),
                   static_cast<std::streamsize>(probes.probes.size() * sizeof(LightProbe)));

        if (!file)
            return std::unexpected("Cannot write " + Core::ToUTF8String(path));
        return {};
    }

    std::optional<LoadedLightmap> LoadLightmap(const std::filesystem::path& path, const World::LightmapAtlas& atlas,
                                               std::uint64_t signature)
    {
        const std::expected<std::vector<std::byte>, std::string> bytes = Core::ReadBinaryFile(path);
        if (!bytes.has_value())
            return std::nullopt;

        std::size_t offset = 0;
        FileHeader header;
        if (!ReadValue(*bytes, offset, header) || header.magic != FileMagic || header.version != FileVersion ||
            header.signature != signature || header.faceCount != atlas.faces.size())
            return std::nullopt;

        std::vector<std::uint32_t> texels(static_cast<std::size_t>(World::LightmapAtlasSize) * World::LightmapAtlasSize, 0);
        for (const World::LightmapFace& face : atlas.faces)
        {
            std::uint32_t width = 0, height = 0;
            if (!ReadValue(*bytes, offset, width) || !ReadValue(*bytes, offset, height) ||
                width != static_cast<std::uint32_t>(face.size.x) || height != static_cast<std::uint32_t>(face.size.y))
                return std::nullopt;

            const std::size_t rowBytes = width * sizeof(std::uint32_t);
            if (offset + rowBytes * height > bytes->size())
                return std::nullopt;
            for (std::uint32_t y = 0; y < height; ++y)
            {
                const std::size_t start = static_cast<std::size_t>(face.position.y + y) * World::LightmapAtlasSize +
                                          static_cast<std::size_t>(face.position.x);
                std::memcpy(texels.data() + start, bytes->data() + offset, rowBytes);
                offset += rowBytes;
            }
        }

        // The probes: a grid of a sane size, and as many probes as it says.
        ProbeGridHeader grid;
        if (!ReadValue(*bytes, offset, grid))
            return std::nullopt;
        const glm::ivec3 size(grid.size[0], grid.size[1], grid.size[2]);
        if (glm::any(glm::lessThan(size, glm::ivec3(0))) || glm::any(glm::greaterThan(size, glm::ivec3(LargestProbeGridSide))))
            return std::nullopt;

        LoadedLightmap loaded{.texels = std::move(texels)};
        loaded.probes.origin = glm::vec3(grid.origin[0], grid.origin[1], grid.origin[2]);
        loaded.probes.spacing = grid.spacing;
        loaded.probes.size = size;
        loaded.probes.probes.resize(static_cast<std::size_t>(size.x) * static_cast<std::size_t>(size.y) *
                                    static_cast<std::size_t>(size.z));
        const std::size_t probeBytes = loaded.probes.probes.size() * sizeof(LightProbe);
        if (offset + probeBytes > bytes->size())
            return std::nullopt;
        std::memcpy(loaded.probes.probes.data(), bytes->data() + offset, probeBytes);
        return loaded;
    }
}
