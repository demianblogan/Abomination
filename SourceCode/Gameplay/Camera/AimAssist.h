#pragma once

#include "Gameplay/Camera/MouseLook.h"

#include <entt/entt.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace Abomination::World
{
    struct ShotTargets;
}

// The help a stick needs to aim: a thumb is slower and coarser than a hand with a mouse. Near a living enemy the view turns
// slower, so it does not fly past, and goes a part of the way with the enemy as it runs. It never aims by itself: the view is
// not pulled onto anybody, and with both sticks at rest it does not move. Only for the gamepad, never for the mouse.
namespace Abomination::Gameplay
{
    struct GameplayState;

    struct AimAssistSettings
    {
        bool isEnabled = true;

        // How far beside an enemy the help begins (an angle from the edge of its body); it grows towards the body and is
        // full on it. Enemies farther than range (meters) get none.
        float margin = glm::radians(4.0f);
        float range = 20.0f;

        // How much slower the stick turns the view on an enemy: 0 not at all, 0.5 half as fast.
        float slowdown = 0.45f;

        // The share of the enemy's movement (across the view, the player's own steps counted too) the view follows.
        float follow = 0.5f;

        // It follows no faster than this (radians per second): a dog leaping past the face must not whirl the view round.
        float maximumFollowSpeed = glm::radians(90.0f);
    };

    struct AimAssist
    {
        AimAssistSettings settings;

        // The enemy helped with now (null: none) and the angles it was at in the last frame.
        entt::entity target = entt::null;
        LookAngles targetAngles;

        // How strong the help is now, 0..1: it follows the place of the aim with a short delay, so it never jerks.
        float strength = 0.0f;
    };

    // Where a view at eyes has to look to see the point.
    [[nodiscard]] LookAngles CalculateAimAngles(const glm::vec3& eyes, const glm::vec3& point);

    // How far a view turns from one direction to another, the shorter way round: x to the right, y down, as the stick turns
    // it (see UpdateStickLook).
    [[nodiscard]] glm::vec2 CalculateTurn(const LookAngles& from, const LookAngles& to);

    // How strong the help is with a view at eyes looking along look and an enemy with its center at center: 1 on its body
    // (a box), falling to 0 at the margin beside it.
    [[nodiscard]] float CalculateAimStrength(const AimAssistSettings& settings, const LookAngles& look, const glm::vec3& eyes,
                                             const glm::vec3& center, const glm::vec3& halfExtents);

    // Once per frame while the gamepad plays: how far the view turns in this frame with the help, given how far the stick
    // alone turns it (stickTurn). The enemies are the living monsters a shot could reach (see World::TraceShot), where they
    // are drawn (interpolationFactor, see Core::CalculateDrawnTransform). isSteering: one of the sticks is pushed.
    [[nodiscard]] glm::vec2 UpdateAimAssist(GameplayState& state, const entt::registry& registry, glm::vec2 stickTurn,
                                            bool isSteering, float interpolationFactor, float deltaTime);

    // No enemy is helped with any more (the mouse plays, the weapon wheel is open).
    void ResetAimAssist(AimAssist& assist) noexcept;
}
