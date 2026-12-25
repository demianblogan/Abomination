#include "Gameplay/Weapons/Axe.h"

#include "Core/Math/BoundingBox.h"
#include "Gameplay/Characters/Health.h"
#include "Gameplay/Characters/PosedBodies.h"
#include "Gameplay/Effects/Effects.h"
#include "Gameplay/Enemies/Corpses.h"
#include "Physics/CharacterBody.h"
#include "World/CollisionTrace.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace Abomination::Gameplay
{
    namespace
    {
        // Smoothstep: 3t^2 - 2t^3, slow at both ends, so the axe starts and stops softly.
        float Ease(float t)
        {
            t = std::clamp(t, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        AxeSwingPose Mix(const AxeSwingPose& from, const AxeSwingPose& to, float t)
        {
            return {.offset = glm::mix(from.offset, to.offset, t), .rotation = glm::mix(from.rotation, to.rotation, t)};
        }

        // The angle (radians) between two directions in the flat (seen from above): how far to the side one is of the
        // other. 0 if either points straight up or down.
        float CalculateFlatAngle(const glm::vec3& a, const glm::vec3& b)
        {
            const glm::vec2 flatA(a.x, a.z);
            const glm::vec2 flatB(b.x, b.z);
            if (glm::length(flatA) < 1e-5f || glm::length(flatB) < 1e-5f)
                return 0.0f;
            return std::acos(std::clamp(glm::dot(glm::normalize(flatA), glm::normalize(flatB)), -1.0f, 1.0f));
        }

        // How far up (positive) or down a direction points (radians from the flat).
        float CalculatePitch(const glm::vec3& direction)
        {
            return std::asin(std::clamp(glm::normalize(direction).y, -1.0f, 1.0f));
        }
    }

    std::optional<World::TraceResult> FindAxeWall(const Core::Transform& eyes, const AxeSettings& settings,
                                                  const World::ShotTargets& targets)
    {
        // A fan of rays across the arc, at the height of the view: the blade sweeps all of it, so a wall anywhere in front
        // within reach is hit, not only where the middle of the screen points. The rays are tried from the middle of the
        // screen outwards, and the first that hits counts: the blow lands where the crosshair is whenever it can.
        constexpr int RaysToEachSide = 3;
        constexpr std::array<int, 2 * RaysToEachSide + 1> Order{0, -1, 1, -2, 2, -3, 3};
        const glm::dvec3 start(eyes.position);
        for (const int ray : Order)
        {
            // -1 at the left edge of the arc, +1 at the right; turning to the left is a positive angle around up.
            const float side = static_cast<float>(ray) / static_cast<float>(RaysToEachSide);
            const glm::quat turn = glm::angleAxis(-side * settings.arcHalfAngle, Core::WorldUp);
            const glm::vec3 direction = turn * (eyes.rotation * Core::LocalForward);
            const glm::dvec3 end = start + glm::dvec3(direction) * static_cast<double>(settings.reach);

            if (const World::TraceResult trace = World::TraceShot(targets, start, end);
                trace.fraction < 1.0 && !trace.hasHitSky)
                return trace;
        }
        return std::nullopt;
    }

    glm::vec3 CalculateCutDirection(const glm::vec3& bladeDirection, const glm::vec3& normal)
    {
        // The blade direction laid flat on the surface; straight across it (no way along it): any direction on it.
        const glm::vec3 along = bladeDirection - normal * glm::dot(bladeDirection, normal);
        if (glm::length(along) > 1e-4f)
            return glm::normalize(along);
        const glm::vec3 helper = std::abs(normal.y) < 0.9f ? Core::WorldUp : glm::vec3(1.0f, 0.0f, 0.0f);
        return glm::normalize(glm::cross(helper, normal));
    }

    float FitCut(const World::ShotTargets& targets, const glm::vec3& point, const glm::vec3& normal, const glm::vec3& along,
                 World::Surface surface, float halfLength)
    {
        // Is there the same surface under a point beside the hit: a short ray from just in front of it into the surface
        // meets a face looking the same way at the same depth (not an edge falling away, nor a step out).
        const auto isOnSurface = [&](const glm::vec3& offset)
        {
            const glm::vec3 probe = point + offset;
            const World::TraceResult trace =
                World::TraceShot(targets, glm::dvec3(probe + normal * 0.05f), glm::dvec3(probe - normal * 0.05f));
            // A body is round (a tube of a dozen sides): its faces turn more from one to the next than a beam's.
            const float sameWay = surface == World::Surface::Body ? 0.8f : 0.97f;
            return std::abs(trace.fraction - 0.5) < 0.3 && glm::dot(glm::vec3(trace.hitNormal), normal) > sameWay &&
                   trace.surface == surface;
        };

        // The cut is long along the blow and thin across it (a third of its length, see AxeCut in TextureGenerator):
        // its two ends and both sides of its middle must lie on the wood. Shrunk until it fits, or none.
        const glm::vec3 across = glm::cross(normal, along);
        for (const float scale : {1.0f, 0.75f, 0.5f})
        {
            const float length = halfLength * scale * 0.9f;
            const float width = halfLength * scale * 0.3f;
            if (isOnSurface(along * length) && isOnSurface(-along * length) && isOnSurface(across * width) &&
                isOnSurface(-across * width))
                return scale;
        }
        return 0.0f;
    }

    float CalculateAxeSwingDuration(const AxeSettings& settings)
    {
        return settings.windUpDuration + settings.strikeDuration + settings.holdDuration + settings.recoverDuration;
    }

    float CalculateAxeHitTime(const AxeSettings& settings)
    {
        return settings.windUpDuration + settings.strikeDuration * 0.5f;
    }

    AxeSwingPose CalculateAxeSwingPose(const AxeSettings& settings, int swingIndex, float secondsSinceSwing)
    {
        const AxeSwingKeyframes& swing = settings.swings[static_cast<std::size_t>(std::clamp(swingIndex, 0, 1))];
        const AxeSwingPose rest;

        // The parts one after another: each eased between its two poses.
        float time = secondsSinceSwing;
        if (time < 0.0f)
            return rest;
        if (time < settings.windUpDuration)
            return Mix(rest, swing.windUp, Ease(time / std::max(settings.windUpDuration, 1e-3f)));
        time -= settings.windUpDuration;
        if (time < settings.strikeDuration)
            return Mix(swing.windUp, swing.strike, Ease(time / std::max(settings.strikeDuration, 1e-3f)));
        time -= settings.strikeDuration;
        if (time < settings.holdDuration)
            return swing.strike;
        time -= settings.holdDuration;
        if (time < settings.recoverDuration)
            return Mix(swing.strike, rest, Ease(time / std::max(settings.recoverDuration, 1e-3f)));
        return rest;
    }

    std::optional<glm::vec3> FindNearestInArc(std::span<const glm::vec3> points, const Core::Transform& eyes,
                                              const AxeSettings& settings)
    {
        const glm::vec3 forward = eyes.rotation * Core::LocalForward;
        const float lookPitch = CalculatePitch(forward);

        std::optional<glm::vec3> nearest;
        float nearestDistance = settings.reach;
        for (const glm::vec3& point : points)
        {
            const glm::vec3 toward = point - eyes.position;
            const float distance = glm::length(toward);
            if (distance > nearestDistance || distance < 1e-4f)
                continue;

            // Inside the arc: to the side as seen from above, and up or down.
            if (CalculateFlatAngle(forward, toward) > settings.arcHalfAngle ||
                std::abs(CalculatePitch(toward) - lookPitch) > settings.verticalHalfAngle)
                continue;
            nearest = point;
            nearestDistance = distance;
        }
        return nearest;
    }

    AxeTarget FindAxeTarget(const entt::registry& registry, entt::entity player, const Core::Transform& eyes,
                            const AxeSettings& settings, World::BrushSet brushes, PosedBodies* bodies)
    {
        AxeTarget target;
        float closestDistance = settings.reach;
        for (const auto [entity, health, body, transform] :
             registry.view<const Health, const Physics::CharacterBody, const Core::Transform>().each())
        {
            // Bodies are hit too (enough blows burst them, see BurstIfTornApart), but not one already sinking away.
            if (entity == player)
                continue;
            if (const Corpse* corpse = registry.try_get<Corpse>(entity); corpse != nullptr && corpse->isSinking)
                continue;

            // What the blade meets first. A character too far away for any part of it is not posed.
            const glm::vec3 center = transform.position;
            const Core::BoundingBox reachBox = CalculateReachBox(center, body.halfExtents, SkinOverBox);
            const glm::dvec3 start(eyes.position);
            if (glm::length(glm::clamp(start, reachBox.minimum, reachBox.maximum) - start) >
                static_cast<double>(closestDistance))
                continue;
            std::optional<glm::vec3> met;
            if (const PosedBodies::Skin* skin = bodies != nullptr ? bodies->FindSkin(entity) : nullptr; skin != nullptr)
            {
                met = FindNearestInArc(skin->positions, eyes, settings);
            }
            else
            {
                // The nearest point of its box; its middle for a box the eyes are inside.
                const glm::vec3 halfExtents(body.halfExtents);
                const glm::vec3 onBox = glm::clamp(eyes.position, center - halfExtents, center + halfExtents);
                const std::array point{glm::length(onBox - eyes.position) > 1e-4f ? onBox : center};
                met = FindNearestInArc(point, eyes, settings);
            }
            if (!met.has_value())
                continue;
            const glm::vec3 nearest = *met;
            const float distance = glm::length(nearest - eyes.position);
            if (distance > closestDistance)
                continue;

            // No wall between the eyes and it: a ray traced from the eyes to the nearest point.
            const World::TraceResult trace = World::TraceBox(brushes, glm::dvec3(eyes.position), glm::dvec3(nearest),
                                                             glm::dvec3(0.0));
            if (trace.fraction < 1.0)
                continue;

            target = {.entity = entity, .point = nearest};
            closestDistance = distance;
        }

        return target;
    }

    AxeTickResult UpdateAxe(entt::registry& registry, entt::entity player, Axe& axe, Effects& effects,
                            const Core::Transform& eyes, const World::ShotTargets& targets,
                            bool isReady, bool wantsToSwing, float tickDuration, PosedBodies* bodies)
    {
        AxeTickResult result;
        const AxeSettings& settings = axe.settings;
        axe.secondsSinceSwing += tickDuration;

        const AxeTarget target = isReady ? FindAxeTarget(registry, player, eyes, settings, targets.walls, bodies)
                                           : AxeTarget{};
        axe.hasTargetInReach = target.entity != entt::null;

        // A new swing, the other one than the last, when the last is over.
        if (isReady && wantsToSwing && axe.secondsSinceSwing >= CalculateAxeSwingDuration(settings))
        {
            axe.swingIndex = 1 - axe.swingIndex;
            axe.secondsSinceSwing = 0.0f;
            axe.hasStruck = false;
            result.hasStartedSwing = true;
        }

        if (axe.hasStruck || axe.secondsSinceSwing < CalculateAxeHitTime(settings))
            return result;
        axe.hasStruck = true;

        const glm::vec3 forward = eyes.rotation * Core::LocalForward;
        if (target.entity == entt::null)
        {
            // Nothing to hurt: the blade may hit a wall or the water within reach; what flies off depends on what it is
            // made of. The blade goes the way of the swing: from the wind-up to the end of the strike, in the axes of the
            // eyes.
            if (const std::optional<World::TraceResult> wall = FindAxeWall(eyes, settings, targets);
                wall.has_value())
            {
                const AxeSwingKeyframes& swing = settings.swings[static_cast<std::size_t>(axe.swingIndex)];
                const glm::vec3 point(wall->endPosition);
                const glm::vec3 normal(wall->hitNormal);
                const glm::vec3 along = CalculateCutDirection(eyes.rotation * (swing.strike.offset - swing.windUp.offset),
                                                              normal);
                const bool isCut = wall->surface == World::Surface::Wood || wall->surface == World::Surface::Body;
                const float cutScale =
                    isCut ? FitCut(targets, point, normal, along, wall->surface, effects.settings.axeCutHalfSize) : 0.0f;
                SpawnAxeImpact(effects, point, normal, wall->surface, along, cutScale);
                result.hasHitWall = true;
                result.hitPoint = point;
                result.hitSurface = wall->surface;
            }
            return result;
        }

        // Across with the swing, and into the body.
        const AxeSwingKeyframes& swing = settings.swings[static_cast<std::size_t>(axe.swingIndex)];
        result.bladeDirection =
            glm::normalize(glm::normalize(eyes.rotation * (swing.strike.offset - swing.windUp.offset)) + forward * 0.5f);
        result.hurtEntity = target.entity;
        result.hasHurt = true;
        result.hitPoint = target.point;
        result.hitSurface = World::Surface::Body;
        // A killed monster dies in its own update (see UpdateMonsters).
        result.hasKilled = ApplyDamage(registry.get<Health>(target.entity), settings.damage);
        return result;
    }
}
