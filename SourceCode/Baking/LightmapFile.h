#pragma once

#include "Baking/LightProbes.h"
#include "Renderer/Light.h"
#include "World/LightmapAtlas.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

// A baked lightmap kept in a file next to its map ("Chapel.map" -> "Chapel.lightmap"), so a level is baked once, not at
// every start. The file holds only the rectangles of the faces, in the order of the atlas, then the light probes of the
// level (see LightProbes.h), and the signature of the map it was baked from: a map changed since then gives another
// signature, and its old lightmap is not used.
namespace Abomination::Baking
{
    // A color of light in 4 bytes, the format of the lightmap texture (GL_RGB9_E5): three numbers of 9 bits that share one
    // exponent of 5 bits, red in the lowest bits. Like a number written as 0.123 x 10^4: the three channels share the
    // "x 10^4", so values from about 0.00002 to 65000 fit, with about 3 decimal digits each. Negative values become 0.
    [[nodiscard]] std::uint32_t PackRGB9E5(const glm::vec3& color);
    [[nodiscard]] glm::vec3 UnpackRGB9E5(std::uint32_t packed);

    // The light of every face packed (see PackRGB9E5) into its rectangle of a whole atlas (LightmapAtlasSize *
    // LightmapAtlasSize luxels, row by row; the luxels no face uses are 0), as the texture takes it.
    [[nodiscard]] std::vector<std::uint32_t> PackLightmap(const World::LightmapAtlas& atlas,
                                                          std::span<const std::vector<glm::vec3>> faceLuxels);

    // A number that changes whenever the bytes of a file change (FNV-1a, 64 bits), mixed with the sun the lightmap was
    // baked with (the Renderer window can move it away from the sun of the map) and the version of the baker: a lightmap
    // is used only with the map, the sun and the baker it was made by.
    [[nodiscard]] std::uint64_t CalculateLightmapSignature(std::span<const std::byte> mapFileBytes, const Renderer::Sun& sun);

    // The file of the lightmap of a map: the same path with the extension ".lightmap".
    [[nodiscard]] std::filesystem::path GetLightmapPath(const std::filesystem::path& mapPath);

    // Writes the rectangles of the faces of atlas out of texels (LightmapAtlasSize * LightmapAtlasSize packed luxels) and
    // the probes.
    [[nodiscard]] std::expected<void, std::string> SaveLightmap(const std::filesystem::path& path,
                                                                const World::LightmapAtlas& atlas,
                                                                std::span<const std::uint32_t> texels,
                                                                const LightProbeGrid& probes, std::uint64_t signature);

    // A lightmap read back from its file.
    struct LoadedLightmap
    {
        // A whole atlas of packed luxels (the luxels no face uses are 0).
        std::vector<std::uint32_t> texels;
        LightProbeGrid probes;
    };

    // Reads a lightmap back. Nothing if there is no file, it was baked from another map (signature) or its faces do not
    // match atlas.
    [[nodiscard]] std::optional<LoadedLightmap> LoadLightmap(const std::filesystem::path& path,
                                                             const World::LightmapAtlas& atlas, std::uint64_t signature);
}
