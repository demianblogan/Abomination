#include "Gameplay/Camera/AimAssist.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Core/Scene/TransformInterpolation.h"
#include "Gameplay/Characters/Health.h"
#include "Gameplay/GameplayState.h"
#include "Gameplay/Player/Player.h"
#include "Gameplay/Player/PlayerDeath.h"
#include "Physics/CharacterBody.h"
#include "World/ShotTargets.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>

namespace Abomination::Gameplay
{
    LookAngles CalculateAimAngles(const glm::vec3& eyes, const glm::vec3& point)
    {
        // Yaw 0 looks along -Z and grows to the left (towards -X), so both are taken with a minus.
        const glm::vec3 offset = point - eyes;
        return {.yaw = std::atan2(-offset.x, -offset.z), .pitch = std::atan2(offset.y, std::hypot(offset.x, offset.z))};
    }

    glm::vec2 CalculateTurn(const LookAngles& from, const LookAngles& to)
    {
        // std::remainder brings the difference into -180..180 degrees: the yaw of the player grows without end.
        const float left = std::remainder(to.yaw - from.yaw, glm::two_pi<float>());
        return {-left, from.pitch - to.pitch};
    }

    float CalculateAimStrength(const AimAssistSettings& settings, const LookAngles& look, const glm::vec3& eyes,
                               const glm::vec3& center, const glm::vec3& halfExtents)
    {
        const float distance = glm::length(center - eyes);
        if (distance > settings.range || distance < 1e-3f)
            return 0.0f;

        // How far the aim is from the middle of the body and how big half of the body looks, as angles. A degree of yaw is
        // shorter the more the view looks up or down, like the degrees of longitude towards the poles.
        const LookAngles toCenter = CalculateAimAngles(eyes, center);
        const glm::vec2 turn = glm::abs(CalculateTurn(look, toCenter)) * glm::vec2(std::cos(toCenter.pitch), 1.0f);
        const glm::vec2 halfSize(std::atan2(glm::max(halfExtents.x, halfExtents.z), distance),
                                 std::atan2(halfExtents.y, distance));

        // How far beside the body: 0 on it.
        const float beside = glm::length(glm::max(turn - halfSize, glm::vec2(0.0f)));
        return 1.0f - glm::smoothstep(0.0f, glm::max(settings.margin, 1e-3f), beside);
    }

    glm::vec2 UpdateAimAssist(GameplayState& state, const entt::registry& registry, glm::vec2 stickTurn, bool isSteering,
                              float interpolationFactor, float deltaTime)
    {
        PROFILE_ZONE();

        // Seconds for the help to come fully, and to go.
        constexpr float EaseDuration = 0.12f;

        // An enemy closer than this seen from above (meters) is at the feet or over the head: its yaw jumps about.
        constexpr float NearestFollowed = 0.4f;

        AimAssist& assist = state.aimAssist;
        const AimAssistSettings& settings = assist.settings;
        if (!settings.isEnabled || state.controlMode != ControlMode::Player || IsPlayerDead(state))
        {
            ResetAimAssist(assist);
            return stickTurn;
        }

        const LookAngles& look = registry.get<LookAngles>(state.player);
        const glm::vec3 eyes = Core::CalculateDrawnTransform(registry, state.player, interpolationFactor).position +
                               glm::vec3(0.0f, PlayerEyeHeight, 0.0f);

        // The enemy the aim is nearest to. Only the ones near the aim are traced to: a wall or a gravestone in the way
        // hides them.
        entt::entity target = entt::null;
        glm::vec3 targetCenter{0.0f};
        float wantedStrength = 0.0f;
        for (const entt::entity monster : state.monsters)
        {
            if (!registry.valid(monster) || !registry.all_of<Health, Physics::CharacterBody, Core::Transform>(monster) ||
                registry.get<Health>(monster).current <= 0.0f)
                continue;

            const glm::vec3 center = Core::CalculateDrawnTransform(registry, monster, interpolationFactor).position;
            const glm::vec3 halfExtents(registry.get<Physics::CharacterBody>(monster).halfExtents);
            const float strength = CalculateAimStrength(settings, look, eyes, center, halfExtents);
            // Of two the aim is on, the one helped with already is kept.
            const bool isBetter = strength > wantedStrength || (strength == wantedStrength && monster == assist.target);
            if (strength <= 0.0f || !isBetter)
                continue;
            if (World::TraceShot(state.shotTargets, glm::dvec3(eyes), glm::dvec3(center)).fraction < 1.0)
                continue;
            target = monster;
            targetCenter = center;
            wantedStrength = strength;
        }

        const float step = deltaTime / EaseDuration;
        assist.strength += glm::clamp(wantedStrength - assist.strength, -step, step);

        glm::vec2 turn = stickTurn * (1.0f - settings.slowdown * assist.strength);
        if (target != entt::null)
        {
            // The enemy moved across the view since the last frame: the view goes a part of the way with it.
            const LookAngles angles = CalculateAimAngles(eyes, targetCenter);
            const glm::vec2 offset(targetCenter.x - eyes.x, targetCenter.z - eyes.z);
            if (isSteering && target == assist.target && glm::length(offset) >= NearestFollowed)
            {
                glm::vec2 follow = CalculateTurn(assist.targetAngles, angles) * settings.follow * assist.strength;
                const float length = glm::length(follow);
                const float longest = settings.maximumFollowSpeed * deltaTime;
                if (length > longest)
                    follow *= longest / length;
                turn += follow;
            }
            assist.targetAngles = angles;
        }
        assist.target = target;
        return turn;
    }

    void ResetAimAssist(AimAssist& assist) noexcept
    {
        assist.target = entt::null;
        assist.strength = 0.0f;
    }
}
