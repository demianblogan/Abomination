#pragma once

#include "Renderer/Assets/MeshData.h"
#include "World/CollisionBrush.h"
#include "World/LightmapAtlas.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

// The grass of a level: small tufts of dry grass on the faces of the ground that have the textures of grass and earth. They
// are not in the map: they are scattered over those faces when the level loads, the same way every time, and drawn as
// one more mesh of the level, lit by its lightmap like the ground they stand on.
namespace Abomination::World
{
    // The texture of the tufts (as the map writes textures).
    inline constexpr const char* GrassTextureName = "Episode1/Grass_DeadTufts";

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
    [[nodiscard]] Renderer::MeshData BuildGrassMesh(const LightmapAtlas& lightmap, std::span<const CollisionBrush> solidBrushes,
                                                    const GrassSettings& settings = {});
}
