#include "Physics/Ragdoll.h"

#include "Core/Profiling/ProfileZone.h"
#include "World/CollisionTrace.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace Abomination::Physics
{
    namespace
    {
        // No point flies faster than this (meters per second), whatever pushed it.
        constexpr float MaximumSpeed = 25.0f;

        // Moves the two points along the line between them until their distance is in its limits, the lighter one more.
        void HoldStick(std::vector<RagdollPoint>& points, const RagdollStick& stick)
        {
            RagdollPoint& first = points[stick.first];
            RagdollPoint& second = points[stick.second];
            const glm::vec3 between = second.position - first.position;
            const float distance = glm::length(between);
            const float wished = std::clamp(distance, stick.shortest, stick.longest);
            if (distance == wished)
                return;

            // Two points in one place have no line between them: apart upwards.
            const glm::vec3 way = distance > 1e-5f ? between / distance : glm::vec3(0.0f, 1.0f, 0.0f);
            const glm::vec3 correction = way * ((distance - wished) / (first.mass + second.mass));
            first.position += correction * second.mass;
            second.position -= correction * first.mass;
        }

        // Moves a knee that is on the wrong side of the line from the hip to the paw back onto that line, and the hip and
        // the paw half as far the other way, so the leg as a whole stays where it was.
        void HoldBend(std::vector<RagdollPoint>& points, const RagdollBend& bend)
        {
            glm::vec3 side = points[bend.front].position - points[bend.back].position;
            const float sideLength = glm::length(side);
            if (sideLength < 1e-4f)
                return;
            side *= (bend.isBackwards ? -1.0f : 1.0f) / sideLength;

            RagdollPoint& root = points[bend.root];
            RagdollPoint& middle = points[bend.middle];
            RagdollPoint& end = points[bend.end];

            // The point of the line nearest to the knee, and how far the knee is from it to the right side.
            const glm::vec3 line = end.position - root.position;
            const float lineLengthSquared = glm::dot(line, line);
            const float along =
                std::clamp(glm::dot(middle.position - root.position, line) / std::max(lineLengthSquared, 1e-8f), 0.0f, 1.0f);
            const float offset = glm::dot(middle.position - (root.position + line * along), side);
            if (offset >= 0.0f)
                return;

            const float ends = root.mass + end.mass;
            const glm::vec3 correction = side * (-offset / (middle.mass + ends));
            middle.position += correction * ends;
            root.position -= correction * middle.mass;
            end.position -= correction * middle.mass;
        }

        // Where a ball that wants to go from start to end gets: it stops at the first surface and slides along it, slowed by
        // rubbing; a second surface (a corner) stops it. start is a place it may be at, so the result is one too.
        glm::vec3 MovePoint(World::BrushSet brushes, const glm::vec3& start, const glm::vec3& end, float radius, float friction)
        {
            const glm::dvec3 halfExtents(static_cast<double>(radius));
            const World::TraceResult hit = World::TraceBox(brushes, glm::dvec3(start), glm::dvec3(end), halfExtents);
            if (hit.fraction >= 1.0 || hit.isStuck)
                return glm::vec3(hit.endPosition);

            // How far it wanted to go into the surface tells how hard it is pressed onto it. Rubbing takes friction times
            // that much of its way along the surface, all of it if there is less: then it does not slide at all.
            const glm::vec3 normal(hit.hitNormal);
            const glm::vec3 stopped(hit.endPosition);
            const float depth = -glm::dot(end - stopped, normal);
            const glm::vec3 wholeWay = end - start;
            const glm::vec3 slide = wholeWay - normal * glm::dot(wholeWay, normal);
            const float slideLength = glm::length(slide);
            if (slideLength < 1e-6f)
                return stopped;
            const float kept = std::max(0.0f, 1.0f - friction * std::max(depth, 0.0f) / slideLength);

            const glm::vec3 wished = start + slide * kept + normal * glm::dot(stopped - start, normal);
            return glm::vec3(World::TraceBox(brushes, glm::dvec3(stopped), glm::dvec3(wished), halfExtents).endPosition);
        }

        // Whether every point is still near the place it had when the places were taken; if one is not, they are taken anew.
        bool IsStill(Ragdoll& ragdoll, float sleepDistance)
        {
            bool isStill = ragdoll.stillPlaces.size() == ragdoll.points.size();
            for (std::size_t index = 0; isStill && index < ragdoll.points.size(); ++index)
                isStill = glm::distance(ragdoll.points[index].position, ragdoll.stillPlaces[index]) <= sleepDistance;
            if (!isStill)
            {
                ragdoll.stillPlaces.clear();
                for (const RagdollPoint& point : ragdoll.points)
                    ragdoll.stillPlaces.push_back(point.position);
            }
            return isStill;
        }
    }

    void FreeRagdoll(Ragdoll& ragdoll, World::BrushSet brushes, const glm::vec3& center)
    {
        for (RagdollPoint& point : ragdoll.points)
        {
            point.position = glm::vec3(World::TraceBox(brushes, glm::dvec3(center), glm::dvec3(point.position),
                                                       glm::dvec3(static_cast<double>(point.radius)))
                                           .endPosition);
            point.positionBefore = point.position;
        }
    }

    void PushRagdoll(Ragdoll& ragdoll, const glm::vec3& place, const glm::vec3& velocity, float reach)
    {
        for (RagdollPoint& point : ragdoll.points)
            point.velocity += velocity * std::max(0.0f, 1.0f - glm::distance(point.position, place) / std::max(reach, 1e-3f));
        ragdoll.isAsleep = false;
        ragdoll.age = 0.0f;
        ragdoll.stillTime = 0.0f;
    }

    void UpdateRagdoll(Ragdoll& ragdoll, World::BrushSet brushes, const RagdollSettings& settings, float gravity,
                       float tickDuration)
    {
        // Asleep too: it is drawn where it lies, not on its way there.
        for (RagdollPoint& point : ragdoll.points)
            point.positionBefore = point.position;
        if (ragdoll.isAsleep || tickDuration <= 0.0f)
            return;

        PROFILE_ZONE();

        ragdoll.age += tickDuration;
        const float calmTime = std::max(0.0f, ragdoll.age - settings.calmDelay);
        const float damping = std::min(settings.damping + calmTime * settings.calmGrowth, settings.maximumDamping);
        const int stepCount = std::max(settings.stepsPerTick, 1);
        const float step = tickDuration / static_cast<float>(stepCount);
        const float speedKept = std::exp(-damping * step);

        std::vector<glm::vec3> starts(ragdoll.points.size());
        for (int stepIndex = 0; stepIndex < stepCount; ++stepIndex)
        {
            // Every point falls on its own.
            for (std::size_t index = 0; index < ragdoll.points.size(); ++index)
            {
                RagdollPoint& point = ragdoll.points[index];
                starts[index] = point.position;
                point.velocity.y -= gravity * step;
                point.velocity *= speedKept;
                if (const float speed = glm::length(point.velocity); speed > MaximumSpeed)
                    point.velocity *= MaximumSpeed / speed;
                point.position += point.velocity * step;
            }

            // The rules bring the points back together.
            for (int iteration = 0; iteration < settings.iterations; ++iteration)
            {
                for (const RagdollBend& bend : ragdoll.bends)
                    HoldBend(ragdoll.points, bend);
                for (const RagdollStick& stick : ragdoll.sticks)
                    HoldStick(ragdoll.points, stick);
            }

            // The level has the last word: whatever the rules want, no point ends in a wall. What is left of its way in this
            // step is its velocity.
            for (std::size_t index = 0; index < ragdoll.points.size(); ++index)
            {
                RagdollPoint& point = ragdoll.points[index];
                point.position = MovePoint(brushes, starts[index], point.position, point.radius, settings.friction);
                point.velocity = (point.position - starts[index]) / step;
            }
        }

        ragdoll.stillTime = IsStill(ragdoll, settings.sleepDistance) ? ragdoll.stillTime + tickDuration : 0.0f;
        if (ragdoll.stillTime >= settings.sleepDelay)
        {
            ragdoll.isAsleep = true;
            for (RagdollPoint& point : ragdoll.points)
                point.velocity = glm::vec3(0.0f);
        }
    }
}
