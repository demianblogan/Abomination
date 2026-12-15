#pragma once

#include "Renderer/Assets/MeshData.h"
#include "World/CollisionBrush.h"
#include "World/LightmapAtlas.h"

#include <glm/vec4.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

// The grass of a level: small tufts of dry grass on the faces of the ground that have the textures of grass and earth. They
// are not in the map: they are scattered over those faces when the level loads, the same way every time, and drawn as
// one more mesh of the level, lit by its lightmap like the ground they stand on.
namespace Abomination::World
{
    // The texture of the tufts (as the map writes textures): GrassKindCount kinds side by side, each a square of it (dry
    // grass, a tussock, seed heads, weeds; see Tools/TextureGenerator/GrassTextures.cs). Every tuft shows one of them.
    inline constexpr const char* GrassTextureName = "Episode1/Grass_Tufts";
    inline constexpr int GrassKindCount = 4;

    // How far the wind sways the tips of the tufts, in meters (see Renderer::MeshRenderer::windSway): hardly, a light
    // breeze over dry grass.
    inline constexpr float GrassWindSway = 0.025f;

    // The grass is drawn in squares of this size (meters, see SplitGrassIntoChunks), and only the squares in view and
    // nearer than GrassDrawDistance (meters): farther away a tuft covers a few pixels, in the fog.
    inline constexpr float GrassChunkSize = 8.0f;
    inline constexpr float GrassDrawDistance = 25.0f;

    // A texture of the ground that grows grass, and how many tufts grow on a square meter of it, on average.
    struct GrassGround
    {
        std::string textureName;
        double tuftsPerSquareMeter = 0.0;
    };

    struct GrassSettings
    {
        // The grounds that grow grass: thick on the dead grass of the courtyard, thinner on the earth of the graveyard
        // (and of the closed parts behind the fences), where the earth still shows between the tufts.
        std::vector<GrassGround> grounds{
            {.textureName = "Episode1/Floor_DeadGrass", .tuftsPerSquareMeter = 5.0},
            {.textureName = "Episode1/Floor_GraveEarth", .tuftsPerSquareMeter = 3.0},
        };

        // The wide ground of the town (faces with their luxels further apart, see LightmapFace::luxelScale) grows grass
        // only inside these rectangles (x0, y0, x1, y1 in map units: the playable town, where the eyes come near), and
        // thinner: this part of the density of its ground. Over all of the town it was millions of tufts.
        std::vector<glm::dvec4> wideGroundAreas;
        double wideGroundShare = 0.35;

        // The height of a tuft in meters: every tuft gets a random one between these. A tuft is as wide as it is high.
        double minimumHeight = 0.2;
        double maximumHeight = 0.36;

        // Another seed scatters the tufts differently; the same seed always gives the same grass.
        std::uint32_t seed = 1;
    };

    // Scatters tufts over every face of the lightmap with the texture of one of the grounds that faces up (a floor, not a
    // slope steeper than about 45 degrees), and returns them as one mesh in game meters. A tuft is three quads crossed
    // like a star around its root, standing up, the whole grass texture on each (the roots on the bottom edge); each quad
    // has triangles facing both ways, so it is seen from both sides with face culling on.
    //
    // Every vertex of a tuft takes the lightmap coordinates of the ground at the root of the tuft, and the fires of that
    // face, with the normal straight up: the tuft gets the light of the ground it grows on, shadows included.
    //
    // A root inside one of solidBrushes (game meters; a wall, a plinth, a grave standing on the ground: the ground goes on
    // under them) grows no tuft.
    //
    // Faces of the wide ground of the town (their luxels further apart, see LightmapFace::luxelScale) grow grass only inside
    // settings.wideGroundAreas, and thinner (settings.wideGroundShare).
    [[nodiscard]] Renderer::MeshData BuildGrassMesh(const LightmapAtlas& lightmap, std::span<const CollisionBrush> solidBrushes,
                                                    const GrassSettings& settings = {});

    // How much of the quad of a tuft casts a shadow in a bake: its blades cover only a part of the picture, and a whole quad
    // would throw a solid shadow. A narrower, lower quad in the middle of the bottom edge stands for them.
    inline constexpr float GrassShadowWidth = 0.5f;
    inline constexpr float GrassShadowHeight = 0.7f;

    // The shadows of the tufts of a grass mesh (BuildGrassMesh) for the baker: one quad per quad of a tuft, GrassShadowWidth
    // as wide and GrassShadowHeight as high, standing on the middle of its bottom edge. Triangles in game meters, every
    // three corners one triangle (two per quad). The baker has no textures, so it sees the blades only so.
    [[nodiscard]] std::vector<glm::vec3> BuildGrassShadowCasters(const Renderer::MeshData& grass);

    // A square of the grass: its tufts as one mesh and a sphere around them (game meters), for culling.
    struct GrassChunk
    {
        Renderer::MeshData mesh;
        glm::vec3 center{0.0f};
        float radius = 0.0f;
    };

    // Splits a grass mesh (BuildGrassMesh) into squares of chunkSize meters on the ground, every tuft into the square of
    // its root, so whole squares out of view or far away are skipped (see Renderer::MeshRenderer::boundsRadius). The
    // sphere of a square holds its tufts swaying in the wind too. Squares without tufts are left out.
    [[nodiscard]] std::vector<GrassChunk> SplitGrassIntoChunks(const Renderer::MeshData& grass, float chunkSize);
}
