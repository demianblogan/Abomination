#pragma once

#include "Baking/LightProbes.h"
#include "Renderer/Light.h"
#include "World/LightmapAtlas.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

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
// level (see LightProbes.h), then the rectangles of the faces once more with the light of their fires, and the signature
// of the map it was baked from: a map changed since then gives another signature, and its old lightmap is not used.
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

    // The light of a white fire of intensity 1 the fire light texture holds at most (see PackFireLight): a fire 25 cm
    // from a wall. Closer, the flicker of the wall stays as strong as there.
    inline constexpr float LargestFireLight = 16.0f;

    // The light of the four fires of a luxel (see Baking::BakedFires) in 4 bytes, the format of the fire light texture
    // (GL_RGBA8, red the first fire, in the lowest bits). Every channel holds sqrt(light / LargestFireLight) in 0..255:
    // the square root gives the dim light far from a fire finer steps than the bright light next to it, where a step is
    // the same part of a larger light. The shader squares it back (see Lit.frag).
    [[nodiscard]] std::uint32_t PackFireLight(const glm::vec4& light);
    [[nodiscard]] glm::vec4 UnpackFireLight(std::uint32_t packed);

    // The light of the fires of every face packed (see PackFireLight) into its rectangle of a whole atlas, as
    // PackLightmap does it with the light.
    [[nodiscard]] std::vector<std::uint32_t> PackFireLightmap(const World::LightmapAtlas& atlas,
                                                              std::span<const std::vector<glm::vec4>> faceFires);

    // A number that changes whenever the bytes of a file change (FNV-1a, 64 bits), mixed with the sun the lightmap was
    // baked with (the Lighting window can move it away from the sun of the map) and the version of the baker: a lightmap
    // is used only with the map, the sun and the baker it was made by. Carriage returns are skipped: git writes a text file
    // with CRLF or LF line ends depending on the machine and the checkout, and the same map must keep its lightmap.
    // The things to pick up (pickup_*) are skipped too, as if they were not in the map: they change nothing of its light,
    // and moving a box of shells must not cost another bake. (They must come last in the file, as the level builder writes
    // them: the numbers in the comments over the entities after them would change.)
    [[nodiscard]] std::uint64_t CalculateLightmapSignature(std::span<const std::byte> mapFileBytes, const Renderer::Sun& sun);

    // The file of the lightmap of a map: the same path with the extension ".lightmap".
    [[nodiscard]] std::filesystem::path GetLightmapPath(const std::filesystem::path& mapPath);

    // Writes the rectangles of the faces of atlas out of texels (LightmapAtlasSize * LightmapAtlasSize packed luxels), the
    // fine and the coarse probes (see Baking::BakeResult), and the rectangles of the faces out of fireTexels (the same,
    // packed by PackFireLight).
    [[nodiscard]] std::expected<void, std::string> SaveLightmap(const std::filesystem::path& path,
                                                                const World::LightmapAtlas& atlas,
                                                                std::span<const std::uint32_t> texels,
                                                                const LightProbeGrid& probes,
                                                                const LightProbeGrid& coarseProbes,
                                                                std::span<const std::uint32_t> fireTexels,
                                                                std::uint64_t signature);

    // A lightmap read back from its file.
    struct LoadedLightmap
    {
        // A whole atlas of packed luxels (the luxels no face uses are 0).
        std::vector<std::uint32_t> texels;
        LightProbeGrid probes;
        LightProbeGrid coarseProbes;

        // A whole atlas of the packed light of the fires (see PackFireLight).
        std::vector<std::uint32_t> fireTexels;
    };

    // Reads a lightmap back. Nothing if there is no file, it was baked from another map (signature) or its faces do not
    // match atlas.
    [[nodiscard]] std::optional<LoadedLightmap> LoadLightmap(const std::filesystem::path& path,
                                                             const World::LightmapAtlas& atlas, std::uint64_t signature);

    // The same from the bytes of a lightmap file already read (the game reads it while the level is built).
    [[nodiscard]] std::optional<LoadedLightmap> LoadLightmap(std::span<const std::byte> bytes,
                                                             const World::LightmapAtlas& atlas, std::uint64_t signature);
}
