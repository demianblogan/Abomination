#pragma once

#include "Renderer/Assets/MeshData.h"
#include "World/CollisionBrush.h"
#include "World/MapData.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Abomination::World
{
    // The class of the entities of water in a map (see Tools/LevelBuilder/Water.cs): their brushes are not part of the
    // world (see GatherWorld), so water is neither solid nor in the lightmap; only the faces of them that look up and are
    // not of nodraw are drawn, as the surface (see Renderer::WaterRenderer).
    inline constexpr const char* WaterClassName = "func_water";

    // The surface of all the water of a map, in meters of the game, and the texture of its faces (the first one found):
    // every face of a func_water brush that faces up (its normal more up than sideways) and is not nodraw, cut into
    // triangles that face up. Nothing if the map has no water.
    struct WaterSurfaceData
    {
        Renderer::MeshData mesh;
        std::string textureName;
    };
    [[nodiscard]] std::optional<WaterSurfaceData> BuildWaterSurface(const MapData& map);

    // How far every point of the water is from what comes out of it (the shores, piles, walls, boats), for the surf at
    // their edges (see Water.frag): a grid over the water, seen from above, one texel every ShoreTexelSize meters, holding
    // the distance to the nearest solid point at the height of the water, 0..255 for 0..MaxShoreDistance meters (farther
    // is 255). Solid texels hold 0.
    //
    // On the same grid, how much each point of the water is covered from the sky (cover, 0..255 for 0..1): 1 under a
    // pier, a bridge or the roof of a boathouse (anything solid up to CoverHeight meters over it), less the higher it is
    // (half at CoverHeight: the sky still comes in from the sides), blurred over CoverBlur meters, so the shade under a
    // pier fades out at its edges. The water under it gets less of the light of the sky (see Water.frag).
    //
    // The grid lies in the plane of the map seen from above, in meters: east (x of the game) along its rows, north (-z of
    // the game) from row to row; texel (i, j) covers corner + (i, j) * ShoreTexelSize to the next one.
    inline constexpr float ShoreTexelSize = 0.25f;
    inline constexpr float MaxShoreDistance = 4.0f;
    inline constexpr float CoverHeight = 8.0f;
    inline constexpr float CoverBlur = 1.0f;
    struct ShoreDistances
    {
        std::vector<std::uint8_t> texels;
        std::vector<std::uint8_t> cover;
        int width = 0;
        int height = 0;
        glm::vec2 corner{0.0f};
    };

    // The distances around the water of waterMesh (flat, see BuildWaterSurface): a texel is solid when its middle, a
    // little over the water, is inside one of brushes (the brushes that stop shots: no clip, which is not seen); covered
    // when a line straight up from there goes through one of them before CoverHeight.
    [[nodiscard]] ShoreDistances BuildShoreDistances(const Renderer::MeshData& waterMesh,
                                                     std::span<const CollisionBrush> brushes);

    // Places on the open water, one for every square of OpenWaterSpacing meters that has any water at least OpenWaterShore
    // meters away from what comes out of it: where the lake is heard from (see Gameplay::WorldSounds). waterMesh and its
    // shore distances; meters of the game, at the height of the water.
    inline constexpr float OpenWaterSpacing = 2.0f;
    inline constexpr float OpenWaterShore = 0.5f;
    [[nodiscard]] std::vector<glm::vec3> FindOpenWater(const Renderer::MeshData& waterMesh, const ShoreDistances& shore);
}
