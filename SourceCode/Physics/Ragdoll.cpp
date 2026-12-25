#include "Physics/Ragdoll.h"

#include "Core/Math/BoundingBox.h"
#include "Core/Profiling/ProfileZone.h"
#include "World/BrushGrid.h"
#include "World/CollisionTrace.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>
#include <glm/vector_relational.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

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

        // The motion of all the points taken as one solid thing: how fast its middle moves and how it spins.
        struct SolidMotion
        {
            glm::vec3 middle{0.0f};
            glm::vec3 velocity{0.0f};
            glm::vec3 spin{0.0f};

            [[nodiscard]] glm::vec3 At(const glm::vec3& place) const
            {
                return velocity + glm::cross(spin, place - middle);
            }
        };

        // The solid motion with the same momentum and spin as the points moving at motions (one for each).
        SolidMotion FindSolidMotion(std::span<const RagdollPoint> points, std::span<const glm::vec3> motions)
        {
            SolidMotion solid;
            float mass = 0.0f;
            for (std::size_t index = 0; index < points.size(); ++index)
            {
                mass += points[index].mass;
                solid.middle += points[index].position * points[index].mass;
                solid.velocity += motions[index] * points[index].mass;
            }
            if (mass <= 0.0f)
                return {};
            solid.middle /= mass;
            solid.velocity /= mass;

            // The spin: the angular momentum divided by the inertia (a matrix: a long body is hard to turn end over end and
            // easy to roll).
            glm::vec3 angularMomentum(0.0f);
            glm::mat3 inertia(1e-6f);
            for (std::size_t index = 0; index < points.size(); ++index)
            {
                const glm::vec3 arm = points[index].position - solid.middle;
                angularMomentum += glm::cross(arm, motions[index]) * points[index].mass;
                inertia += (glm::mat3(glm::dot(arm, arm)) - glm::outerProduct(arm, arm)) * points[index].mass;
            }
            solid.spin = glm::inverse(inertia) * angularMomentum;
            return solid;
        }

        // The turn of a thin piece whose bone points along way now: turned with its parent, then the shortest way.
        glm::mat3 CalculateThinTurn(const RagdollPiece& piece, const glm::mat3& parentTurn, const glm::vec3& way)
        {
            const glm::vec3 from = parentTurn * piece.bone;
            const glm::vec3 across = glm::cross(from, way);
            const float sine = glm::length(across);
            if (sine < 1e-6f)
                return parentTurn;
            const float angle = std::atan2(sine, glm::dot(from, way));
            return glm::mat3_cast(glm::angleAxis(angle, across / sine)) * parentTurn;
        }

        glm::mat3 CalculateTurn(const RagdollPiece& piece, const glm::mat3& parentTurn, std::span<const glm::vec3> positions)
        {
            // The inverse of a frame (axes of length 1 at right angles) is its transpose.
            if (piece.frame[0] != NoPoint)
                return CalculatePieceFrame(positions[piece.frame[0]], positions[piece.frame[1]], positions[piece.frame[2]]) *
                       glm::transpose(piece.standingFrame);
            const glm::vec3 bone = positions[piece.second] - positions[piece.first];
            const float length = glm::length(bone);
            return length > 1e-5f ? CalculateThinTurn(piece, parentTurn, bone / length) : parentTurn;
        }

        // The two angles of a bone that points along way, as its parent sees it (see MeasurePieceSwing).
        glm::vec2 CalculateSwing(const RagdollPiece& piece, const glm::mat3& parentTurn, const glm::vec3& way)
        {
            const glm::vec3 seen = glm::transpose(parentTurn) * way;
            return {std::atan2(glm::dot(seen, piece.forwardAxis), glm::dot(seen, piece.bone)),
                    std::asin(std::clamp(glm::dot(seen, piece.sideAxis), -1.0f, 1.0f))};
        }

        // Turns the points around pivot by angle (radians) around axis.
        void TurnPoints(std::vector<RagdollPoint>& points, std::span<const std::size_t> indices, const glm::vec3& pivot,
                             const glm::vec3& axis, float angle)
        {
            const glm::quat turn = glm::angleAxis(angle, axis);
            for (const std::size_t index : indices)
            {
                RagdollPoint& point = points[index];
                point.position = pivot + turn * (point.position - pivot);
            }
        }

        // Brings every piece that swings too far back to its limit, and every piece by the part of its swing called
        // stiffness back to the standing pose. The piece and the one it hangs from turn against each other around their
        // joint, the one that is easier to turn more. What that moved and turned the body as a whole is taken back at the
        // end: a joint gives it neither speed nor spin (else it would fly up by itself).
        void HoldPieces(Ragdoll& ragdoll, std::vector<glm::vec3>& positions, std::vector<glm::mat3>& turns, float stiffness)
        {
            std::vector<RagdollPoint>& points = ragdoll.points;
            const auto read = [&]
            {
                positions.clear();
                for (const RagdollPoint& point : points)
                    positions.push_back(point.position);
            };
            read();
            const std::vector<glm::vec3> starts = positions;
            turns.clear();
            for (std::size_t index = 0; index < ragdoll.pieces.size(); ++index)
            {
                const RagdollPiece& piece = ragdoll.pieces[index];
                if (index == 0)
                {
                    turns.push_back(CalculateTurn(piece, glm::mat3(1.0f), positions));
                    continue;
                }

                const glm::vec3 pivot = points[piece.first].position;
                const glm::vec3 bone = points[piece.second].position - pivot;
                const float length = glm::length(bone);
                if (length < 1e-5f)
                {
                    turns.push_back(turns[piece.parent]);
                    continue;
                }

                // Where it may point: the swing cut to its limits, turned back into the world.
                const glm::vec3 way = bone / length;
                const glm::vec2 swing = CalculateSwing(piece, turns[piece.parent], way);
                if (stiffness == 0.0f && swing.x >= -piece.backward && swing.x <= piece.forward && swing.y >= -piece.left &&
                    swing.y <= piece.right)
                {
                    turns.push_back(CalculateTurn(piece, turns[piece.parent], positions));
                    continue;
                }
                const float forward = std::clamp(swing.x, -piece.backward, piece.forward) * (1.0f - stiffness);
                const float side = std::clamp(swing.y, -piece.left, piece.right) * (1.0f - stiffness);
                const glm::vec3 seen =
                    (piece.bone * std::cos(forward) + piece.forwardAxis * std::sin(forward)) * std::cos(side) +
                    piece.sideAxis * std::sin(side);
                const glm::vec3 wished = turns[piece.parent] * seen;

                const glm::vec3 across = glm::cross(way, wished);
                const float sine = glm::length(across);
                if (sine > 1e-5f)
                {
                    const glm::vec3 axis = across / sine;
                    const float angle = std::atan2(sine, glm::dot(way, wished));

                    // How hard each side is to turn around the axis: the mass of every point times its distance squared.
                    const auto measureInertia = [&](std::span<const std::size_t> indices)
                    {
                        float inertia = 1e-6f;
                        for (const std::size_t point : indices)
                        {
                            const glm::vec3 arm = glm::cross(axis, points[point].position - pivot);
                            inertia += points[point].mass * glm::dot(arm, arm);
                        }
                        return inertia;
                    };
                    const float own = measureInertia(piece.points);
                    const float parent = measureInertia(piece.parentPoints);
                    const float parentAngle = -angle * own / (own + parent);
                    TurnPoints(points, piece.points, pivot, axis, angle * parent / (own + parent));
                    TurnPoints(points, piece.parentPoints, pivot, axis, parentAngle);
                    turns[piece.parent] = glm::mat3_cast(glm::angleAxis(parentAngle, axis)) * turns[piece.parent];
                    read();
                }
                turns.push_back(CalculateTurn(piece, turns[piece.parent], positions));
            }

            for (std::size_t index = 0; index < points.size(); ++index)
                positions[index] = points[index].position - starts[index];
            const SolidMotion moved = FindSolidMotion(points, positions);
            for (RagdollPoint& point : points)
                point.position -= moved.At(point.position);
        }

        void HoldRules(Ragdoll& ragdoll, int iterations, float stiffness)
        {
            std::vector<glm::vec3> positions;
            std::vector<glm::mat3> turns;
            for (int iteration = 0; iteration < iterations; ++iteration)
            {
                if (!ragdoll.pieces.empty())
                    HoldPieces(ragdoll, positions, turns, iteration == 0 ? stiffness : 0.0f);
                for (const RagdollStick& stick : ragdoll.sticks)
                    HoldStick(ragdoll.points, stick);
            }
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

        // The brushes around the body, found once for the hundreds of traces of a tick: every point looking for them in the
        // level by itself took most of the time.
        class NearLevel
        {
        public:
            explicit NearLevel(World::BrushSet level)
                : m_level(level)
            {}

            // The brushes for points going from starts to their positions now.
            World::BrushSet Find(std::span<const glm::vec3> starts, std::span<const RagdollPoint> points)
            {
                // A point sliding along a surface may leave the box of its way, but by no more than the way is long.
                glm::vec3 low(std::numeric_limits<float>::max());
                glm::vec3 high(std::numeric_limits<float>::lowest());
                for (std::size_t index = 0; index < points.size(); ++index)
                {
                    const RagdollPoint& point = points[index];
                    const float reach = point.radius + glm::distance(starts[index], point.position) + 0.01f;
                    low = glm::min(low, glm::min(starts[index], point.position) - reach);
                    high = glm::max(high, glm::max(starts[index], point.position) + reach);
                }

                // A little farther around, for the next steps; anew once the body leaves that.
                constexpr double Spare = 0.25;
                const glm::dvec3 lowest(low), highest(high);
                if (!m_isFound || glm::any(glm::lessThan(lowest, m_box.minimum)) ||
                    glm::any(glm::greaterThan(highest, m_box.maximum)))
                {
                    m_box = {.minimum = lowest - Spare, .maximum = highest + Spare};
                    World::GatherBrushesInBox(m_level, m_box, m_found);
                    m_isFound = true;
                }
                World::BrushSet found = m_level;
                found.nearBrushes = &m_found;
                return found;
            }

        private:
            World::BrushSet m_level;
            Core::BoundingBox m_box;
            std::vector<std::uint32_t> m_found;
            bool m_isFound = false;
        };

        // A bone far too long has its end caught behind a corner or a thin wall, where the rules pull it against the wall
        // forever. The end is set back to where it belongs, from the joint as far as the level lets it.
        void FreeCaughtEnds(Ragdoll& ragdoll, World::BrushSet brushes)
        {
            constexpr float CaughtStretch = 1.1f;
            for (const RagdollStick& stick : ragdoll.sticks)
            {
                const RagdollPoint& joint = ragdoll.points[stick.first];
                RagdollPoint& end = ragdoll.points[stick.second];
                const float length = glm::distance(joint.position, end.position);
                if (length <= stick.longest * CaughtStretch)
                    continue;
                const glm::vec3 wished = joint.position + (end.position - joint.position) * (stick.longest / length);
                const World::TraceResult way = World::TraceBox(brushes, glm::dvec3(joint.position), glm::dvec3(wished),
                                                               glm::dvec3(static_cast<double>(end.radius)));
                if (way.startsInSolid)
                    continue;
                end.position = glm::vec3(way.endPosition);
                end.velocity = joint.velocity;
            }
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

    glm::mat3 CalculatePieceFrame(const glm::vec3& first, const glm::vec3& second, const glm::vec3& third)
    {
        const auto normalize = [](const glm::vec3& vector, const glm::vec3& otherwise)
        {
            const float length = glm::length(vector);
            return length > 1e-6f ? vector / length : otherwise;
        };
        const glm::vec3 x = normalize(second - first, {1.0f, 0.0f, 0.0f});
        const glm::vec3 z = normalize(glm::cross(x, third - first), {0.0f, 0.0f, 1.0f});
        return {x, glm::cross(z, x), z};
    }

    std::vector<glm::mat3> CalculatePieceTurns(const Ragdoll& ragdoll, std::span<const glm::vec3> positions)
    {
        std::vector<glm::mat3> turns;
        for (const RagdollPiece& piece : ragdoll.pieces)
            turns.push_back(CalculateTurn(piece, turns.empty() ? glm::mat3(1.0f) : turns[piece.parent], positions));
        return turns;
    }

    glm::vec2 MeasurePieceSwing(const Ragdoll& ragdoll, std::size_t piece)
    {
        std::vector<glm::vec3> positions;
        for (const RagdollPoint& point : ragdoll.points)
            positions.push_back(point.position);
        const RagdollPiece& measured = ragdoll.pieces[piece];
        return CalculateSwing(measured, CalculatePieceTurns(ragdoll, positions)[measured.parent],
                              glm::normalize(positions[measured.second] - positions[measured.first]));
    }

    void RelaxRagdoll(Ragdoll& ragdoll)
    {
        constexpr int Iterations = 30;
        HoldRules(ragdoll, Iterations, 0.0f);
        for (RagdollPoint& point : ragdoll.points)
            point.positionBefore = point.position;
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
        const float stiffness = 1.0f - std::exp(-settings.jointStiffness * step);
        const float jointLoss = 1.0f - std::exp(-settings.jointDamping * step);

        std::vector<glm::vec3> starts(ragdoll.points.size());
        NearLevel nearLevel(brushes);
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
            HoldRules(ragdoll, settings.iterations, stiffness);

            // The level has the last word: whatever the rules want, no point ends in a wall. What is left of its way in this
            // step is its velocity.
            const World::BrushSet around = nearLevel.Find(starts, ragdoll.points);
            for (std::size_t index = 0; index < ragdoll.points.size(); ++index)
            {
                RagdollPoint& point = ragdoll.points[index];
                point.position = MovePoint(around, starts[index], point.position, point.radius, settings.friction);
                point.velocity = (point.position - starts[index]) / step;
            }
            if (!ragdoll.pieces.empty())
            {
                // The points lose a part of their motion against the body as a whole, which goes on flying and spinning as
                // it did, only stiffer (the damping of Müller's paper).
                std::vector<glm::vec3> velocities;
                for (const RagdollPoint& point : ragdoll.points)
                    velocities.push_back(point.velocity);
                const SolidMotion whole = FindSolidMotion(ragdoll.points, velocities);
                for (RagdollPoint& point : ragdoll.points)
                    point.velocity = glm::mix(point.velocity, whole.At(point.position), jointLoss);
            }
        }

        FreeCaughtEnds(ragdoll, brushes);

        const float sleepDistance = settings.sleepDistance * (1.0f + calmTime * settings.sleepGrowth);
        ragdoll.stillTime = IsStill(ragdoll, sleepDistance) ? ragdoll.stillTime + tickDuration : 0.0f;
        if (ragdoll.stillTime >= settings.sleepDelay || ragdoll.age >= settings.longestTime)
        {
            ragdoll.isAsleep = true;
            for (RagdollPoint& point : ragdoll.points)
                point.velocity = glm::vec3(0.0f);
        }
    }
}
