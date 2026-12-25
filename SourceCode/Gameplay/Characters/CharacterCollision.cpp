#include "Gameplay/Characters/CharacterCollision.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Gameplay/Enemies/Corpses.h"
#include "Physics/CharacterBody.h"
#include "Physics/CharacterMovement.h"

#include <glm/geometric.hpp>

#include <cmath>
#include <cstddef>

namespace Abomination::Gameplay
{
    namespace
    {
        // How fast a character slides off the back of another (meters per second, along the floor).
        constexpr float SlideOffSpeed = 4.0f;
    }

    std::span<const World::CollisionBrush> GatherCharacterBoxes(const entt::registry& registry, entt::entity mover,
                                                                std::vector<World::CollisionBrush>& memory)
    {
        PROFILE_ZONE();

        // The boxes are shaped over the ones of the last call; a new one is added only when there are more characters
        // than ever before. Memory never shrinks: a removed box would free its planes, and the next call would allocate
        // them again.
        std::size_t count = 0;
        const auto characters = registry.view<const Physics::CharacterBody, const Core::Transform>(entt::exclude<Corpse>);
        for (const auto [entity, body, transform] : characters.each())
        {
            if (entity == mover)
                continue;

            if (count == memory.size())
                memory.emplace_back();
            World::ShapeBoxCollisionBrush(memory[count], glm::dvec3(transform.position), body.halfExtents);
            ++count;
        }

        return std::span<const World::CollisionBrush>(memory).first(count);
    }

    void SlideOffCharacters(entt::registry& registry, entt::entity mover, World::BrushSet brushes)
    {
        Physics::CharacterBody& body = registry.get<Physics::CharacterBody>(mover);
        const Core::Transform& transform = registry.get<Core::Transform>(mover);
        if (!body.isOnGround || Physics::IsOnGround(brushes, glm::dvec3(transform.position), body.halfExtents))
            return;

        const auto characters = registry.view<const Physics::CharacterBody, const Core::Transform>(entt::exclude<Corpse>);
        for (const auto [entity, other, otherTransform] : characters.each())
        {
            if (entity == mover)
                continue;

            // The character under it: their boxes overlap seen from above.
            const glm::vec3 offset = transform.position - otherTransform.position;
            const bool isBelow = std::abs(offset.x) < static_cast<float>(body.halfExtents.x + other.halfExtents.x) &&
                                 std::abs(offset.z) < static_cast<float>(body.halfExtents.z + other.halfExtents.z) &&
                                 offset.y > 0.0f;
            if (!isBelow)
                continue;

            glm::vec3 away(offset.x, 0.0f, offset.z);
            const float length = glm::length(away);
            away = length > 1e-3f ? away / length : glm::vec3(1.0f, 0.0f, 0.0f);
            body.velocity.x = away.x * SlideOffSpeed;
            body.velocity.z = away.z * SlideOffSpeed;
            body.isOnGround = false;
            return;
        }
    }
}
