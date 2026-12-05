#pragma once

#include <glm/vec3.hpp>

namespace Abomination::Renderer
{
    // The fog of a level: air full of haze, in which far surfaces fade into its color. It is densest at baseHeight and
    // thins out upwards, halving every ln(2) / heightFalloff meters, so it lies low over the ground (height fog). The
    // level reads it from its map (see World::ReadMapFog); density 0 is no fog.
    struct Fog
    {
        // Linear values: what a surface fades into.
        glm::vec3 color{0.15f};

        // How much of the light the fog takes per meter at baseHeight: after d meters, exp(-density * d) of it is left.
        float density = 0.0f;

        // Per meter upwards (see above), and the height (meters, in the world) where the fog is as dense as density.
        float heightFalloff = 0.1f;
        float baseHeight = 0.0f;
    };

    // How much of a surface is still seen through the fog (1 all of it, 0 only fog): the light it sends to the eyes is
    // weakened by all the fog along the way. The way goes distance meters from the eyes at cameraHeight to the surface at
    // pointHeight; its fog is the density integrated along it: the density at the eyes times the distance times the
    // average of exp(-falloff * rise) over the rise, (1 - exp(-rise)) / rise, or 1 on a level way. Lit.frag and
    // Sprite.frag compute exactly this (CalculateFogTransmittance).
    [[nodiscard]] float CalculateFogTransmittance(const Fog& fog, float distance, float cameraHeight, float pointHeight);
}
