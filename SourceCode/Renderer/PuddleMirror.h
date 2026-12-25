#pragma once

#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>

namespace Abomination::Renderer
{
    // The top of a puddle: a flat mirror, level on the square, tilted as the ground on a street (game meters).
    //
    // The reflections found on the screen (see ScreenReflections) know a dog only as it is seen from the eyes. A puddle sees
    // it from below: its belly, its chest, the underside of its jaw are not on the screen, and what was found instead was
    // drawn out into long streaks. So the creatures are drawn a second time for the puddles, mirrored in the plane of
    // the puddle they are seen in (see PlanarReflection), and only the walls, the ground and the fires are looked for on
    // the screen.
    struct PuddleMirror
    {
        glm::vec3 center{0.0f};
        glm::vec3 normal{0.0f, 1.0f, 0.0f};

        // Of a circle around the center that holds the whole puddle.
        float radius = 0.0f;
    };

    // The puddle in which the eyes see the reflection of a creature (a sphere around it): where the way from the eyes to the
    // mirrored creature crosses the plane of a puddle, that puddle must be, or be near enough for a part of the creature.
    // Of several the one nearest to that place. Nothing if there is none, or the eyes or the creature are under it.
    [[nodiscard]] std::optional<std::size_t> FindPuddleReflecting(std::span<const PuddleMirror> puddles,
                                                                  const glm::vec3& eyes, const glm::vec3& creatureCenter,
                                                                  float creatureRadius);
}
