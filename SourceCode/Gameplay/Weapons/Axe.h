#pragma once

#include "Audio/SoundEvent.h"
#include "Core/Scene/Transform.h"
#include "World/CollisionTrace.h"
#include "World/ShotTargets.h"

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <optional>
#include <span>

#include <entt/entt.hpp>

namespace Abomination::World
{
    struct BrushSet;
}

namespace Abomination::Gameplay
{
    struct Effects;
    class PosedBodies;

    // Where the axe is at one moment of a swing, relative to where it is held (see WeaponViewModel::offset and rotation):
    // moved (meters, in the axes of the eyes: right, up, back) and turned around its middle (radians, in the axes of the
    // eyes: around the axis to the right (positive: the head goes back), up (positive: to the left) and back (positive:
    // counter-clockwise as the player sees it)).
    struct AxeSwingPose
    {
        glm::vec3 offset{0.0f};
        glm::vec3 rotation{0.0f};
    };

    // One swing: the axe drawn back (windUp), then brought across to the end of the blow (strike). Held there for a
    // moment, it comes back to where it is held.
    struct AxeSwingKeyframes
    {
        AxeSwingPose windUp;
        AxeSwingPose strike;
    };

    // Values a designer tunes (in the Axe tab of the Player window).
    struct AxeSettings
    {
        // How far the axe reaches (meters from the eyes to the nearest point of what it hits), and how wide its arc is:
        // half the angle to the sides of where the player looks, and half the angle up and down.
        float reach = 1.58f;
        float arcHalfAngle = glm::radians(40.0f);
        float verticalHalfAngle = glm::radians(18.0f);

        // The damage of a hit (a dog has 50 health: one hit kills it). A blow does not push away.
        float damage = 50.0f;

        // How long the parts of a swing take (seconds): drawing back, the blow, holding at its end, coming back. The blow
        // hits halfway through the strike. The next swing can start when the axe is back.
        float windUpDuration = 0.14f;
        float strikeDuration = 0.10f;
        float holdDuration = 0.06f;
        float recoverDuration = 0.25f;

        // The trail behind the blade while it strikes (see CalculateAxeTrail): whether it is drawn, the line of the edge
        // of the blade it is left by (meters in the model: the axe points along -Z, its edge up along +Y), how long a
        // piece of it lasts (seconds), and how opaque it is where it is new, at the edge.
        bool isTrailShown = true;
        glm::vec3 trailInner{0.0f, 0.10f, -0.14f};
        glm::vec3 trailOuter{0.0f, 0.10f, -0.26f};
        float trailDuration = 0.12f;
        float trailOpacity = 0.35f;

        // The two swings, by turns: from the right down to the left, then back from the left to the right.
        std::array<AxeSwingKeyframes, 2> swings{{
            {
                .windUp = {.offset = {0.06f, 0.24f, 0.05f},
                           .rotation = {glm::radians(30.0f), glm::radians(18.0f), glm::radians(-25.0f)}},
                .strike = {.offset = {-0.30f, -0.12f, -0.05f},
                           .rotation = {glm::radians(-50.0f), glm::radians(10.0f), glm::radians(30.0f)}},
            },
            {
                .windUp = {.offset = {-0.37f, 0.15f, 0.02f},
                           .rotation = {glm::radians(25.0f), glm::radians(-22.0f), glm::radians(30.0f)}},
                .strike = {.offset = {0.12f, -0.12f, -0.05f},
                           .rotation = {glm::radians(-45.0f), glm::radians(-51.0f), glm::radians(-25.0f)}},
            },
        }};
    };

    // The time of a whole swing (seconds): from the press until the axe is back where it is held.
    [[nodiscard]] float CalculateAxeSwingDuration(const AxeSettings& settings);

    // When a swing hits (seconds after it starts): halfway through the strike.
    [[nodiscard]] float CalculateAxeHitTime(const AxeSettings& settings);

    // Where the axe is secondsSinceSwing after the start of swing number swingIndex (0 or 1): eased from where it is held
    // to the wind-up, to the end of the strike, held, and eased back. Before a swing and after it: nothing moved.
    [[nodiscard]] AxeSwingPose CalculateAxeSwingPose(const AxeSettings& settings, int swingIndex, float secondsSinceSwing);

    // Component of the player: the axe, their weapon in slot 1 (see WeaponSwitch).
    // The sounds of the axe: the swing through the air, and the blow on what it lands on (a body for something with
    // health), one event per surface.
    struct AxeSounds
    {
        Audio::SoundEventHandle swing;
        std::array<Audio::SoundEventHandle, World::SurfaceCount> hits{};
    };

    struct Axe
    {
        AxeSettings settings;
        AxeSounds sounds;

        // The swing going on: which of the two (they come by turns), how long since it started (large: none), and whether
        // its blow has already been looked for.
        int swingIndex = 1;
        float secondsSinceSwing = 1000.0f;
        bool hasStruck = true;

        // Something to hit is within reach now (see FindAxeTarget): the crosshair shows a ring.
        bool hasTargetInReach = false;

        // Debug (the Axe tab of the Player window): the axe in the hands held still at one moment of a swing, to set the
        // poses of the swings while looking at them.
        bool isPreviewing = false;
        int previewSwingIndex = 0;
        float previewTime = 0.0f;
    };

    // What a blow of the axe hits: the nearest entity with Health and a CharacterBody (not the player) inside the arc and
    // within reach, seen from the eyes (no wall between them), and where the blow lands on it: the nearest place of its skin
    // inside the arc (bodies), or of its box if it has no skin or bodies is not given. entity is entt::null when nothing is
    // there.
    struct AxeTarget
    {
        entt::entity entity = entt::null;
        glm::vec3 point{0.0f};
    };
    [[nodiscard]] AxeTarget FindAxeTarget(const entt::registry& registry, entt::entity player, const Core::Transform& eyes,
                                          const AxeSettings& settings, World::BrushSet brushes,
                                          PosedBodies* bodies = nullptr);

    // The point nearest to the eyes of those within reach and inside the arc; nothing if none is.
    [[nodiscard]] std::optional<glm::vec3> FindNearestInArc(std::span<const glm::vec3> points, const Core::Transform& eyes,
                                                            const AxeSettings& settings);

    // The surface a blow hits when there is nothing to hurt: the nearest hit of a fan of rays across the arc, within
    // reach, on the walls, the water or the models (see World::ShotTargets); none: nothing there. Its surface tells what it
    // is made of.
    [[nodiscard]] std::optional<World::TraceResult> FindAxeWall(const Core::Transform& eyes, const AxeSettings& settings,
                                                                const World::ShotTargets& targets);

    // The way a cut lies on a surface facing normal: the way the blade went (bladeDirection), laid flat on it.
    [[nodiscard]] glm::vec3 CalculateCutDirection(const glm::vec3& bladeDirection, const glm::vec3& normal);

    // How big a cut in wood (or a body) at point can be (1: halfLength, 0.75, 0.5; 0: none) for its ends and sides, along
    // and across along, to lie on the same flat surface: a cut at the edge of a beam does not hang out over the air.
    [[nodiscard]] float FitCut(const World::ShotTargets& targets, const glm::vec3& point, const glm::vec3& normal,
                               const glm::vec3& along, World::Surface surface, float halfLength);

    // What happened to the axe in one tick (see UpdateAxe).
    struct AxeTickResult
    {
        bool hasStartedSwing = false;
        bool hasHurt = false;
        bool hasKilled = false;
        bool hasHitWall = false;

        // Where the blow landed (on something hurt or on a wall) and on what: a Body for something hurt.
        glm::vec3 hitPoint{0.0f};
        World::Surface hitSurface = World::Surface::Stone;

        // What was hurt (it bleeds, see WeaponSystem), and the way the blade went through it (length 1).
        entt::entity hurtEntity = entt::null;
        glm::vec3 bladeDirection{0.0f, 0.0f, -1.0f};
    };

    // Once per tick: starts a swing when wantsToSwing, the axe is in the hands and up (isReady) and the last swing is
    // over, and lands its blow when the time comes: hurts the target, or hits a wall or the water within reach. Also
    // finds whether something is within reach now (Axe::hasTargetInReach), while isReady. bodies: see FindAxeTarget.
    AxeTickResult UpdateAxe(entt::registry& registry, entt::entity player, Axe& axe, Effects& effects,
                            const Core::Transform& eyes, const World::ShotTargets& targets,
                            bool isReady, bool wantsToSwing, float tickDuration, PosedBodies* bodies = nullptr);
}
