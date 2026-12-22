#pragma once

#include "World/BrushGrid.h"

#include <glm/vec3.hpp>

// The wind of the world, the same for everything it carries (the wisps of fog, the leaves): one direction and the gusts
// the grass sways by. And where it blows: only under the open sky.
namespace Abomination::Gameplay
{
    // Where the wind blows (a unit vector, level): the way the clouds drift.
    [[nodiscard]] glm::vec3 GetWindDirection();

    // How strong the wind is at a place (meters) at time (seconds, see Renderer::SceneLighting::windTime): 0.5 in a lull
    // to 1 in a gust, a slow wave running over the ground. The same wave as in Lit.vert, so the leaves fly up where the
    // grass bends most.
    [[nodiscard]] float CalculateGust(const glm::vec3& position, float time);

    // What the things in the wind lie on and are stopped by (see World::Level::GetShotBrushes and GetWaterBrushes).
    struct WindGround
    {
        World::BrushSet walls;
        World::BrushSet water;
    };

    // Whether the sky is right above a point: a ray straight up meets a face of the sky (or nothing at all, in a level
    // without a sky over it) before any roof. Inside a wall: no. walls: the brushes of shots (see
    // World::Level::GetShotBrushes).
    [[nodiscard]] bool IsUnderSky(const World::BrushSet& walls, const glm::vec3& point);
}
