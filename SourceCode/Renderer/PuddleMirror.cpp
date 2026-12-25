#include "Renderer/PuddleMirror.h"

#include <glm/geometric.hpp>

namespace Abomination::Renderer
{
    std::optional<std::size_t> FindPuddleReflecting(std::span<const PuddleMirror> puddles, const glm::vec3& eyes,
                                                    const glm::vec3& creatureCenter, float creatureRadius)
    {
        std::optional<std::size_t> nearest;
        float nearestDistance = 0.0f;
        for (std::size_t index = 0; index < puddles.size(); ++index)
        {
            const PuddleMirror& puddle = puddles[index];
            const float eyeHeight = glm::dot(eyes - puddle.center, puddle.normal);
            const float creatureHeight = glm::dot(creatureCenter - puddle.center, puddle.normal);
            if (eyeHeight <= 0.0f || creatureHeight <= 0.0f)
                continue;

            // The mirrored creature is as far under the plane as the creature is over it, so the way from the eyes crosses
            // the plane at the part eyeHeight / (eyeHeight + creatureHeight) of it.
            const glm::vec3 mirrored = creatureCenter - 2.0f * creatureHeight * puddle.normal;
            const glm::vec3 crossing = glm::mix(eyes, mirrored, eyeHeight / (eyeHeight + creatureHeight));

            const float distance = glm::distance(crossing, puddle.center) - puddle.radius;
            if (distance < creatureRadius && (!nearest.has_value() || distance < nearestDistance))
            {
                nearest = index;
                nearestDistance = distance;
            }
        }
        return nearest;
    }
}
