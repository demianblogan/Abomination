#include "Physics/Ragdoll.h"
#include "World/CollisionTrace.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace Abomination::Physics
{
    namespace
    {
        constexpr float Tick = 1.0f / 60.0f;
        constexpr float Gravity = 25.0f;

        // A solid box from low to high.
        World::CollisionBrush MakeBox(const glm::dvec3& low, const glm::dvec3& high)
        {
            return World::CreateBoxCollisionBrush((low + high) * 0.5, (high - low) * 0.5);
        }

        // A floor with its top at 0.
        std::vector<World::CollisionBrush> MakeFloor()
        {
            return {MakeBox({-20.0, -1.0, -20.0}, {20.0, 0.0, 20.0})};
        }

        void Simulate(Ragdoll& ragdoll, const std::vector<World::CollisionBrush>& brushes, float seconds)
        {
            for (float time = 0.0f; time < seconds; time += Tick)
                UpdateRagdoll(ragdoll, brushes, {}, Gravity, Tick);
        }

        void AddStick(Ragdoll& ragdoll, std::size_t first, std::size_t second, float shortest = 1.0f, float longest = 1.0f)
        {
            const float length = glm::distance(ragdoll.points[first].position, ragdoll.points[second].position);
            ragdoll.sticks.push_back(
                {.first = first, .second = second, .shortest = length * shortest, .longest = length * longest});
        }

        // Something like a dog, its paws height above the floor: 0-3 hips and shoulders (left, right), 4 the top of the
        // back, 5 the head, then a knee and a paw for each leg.
        Ragdoll MakeBeast(float height)
        {
            Ragdoll beast;
            const auto add = [&](float x, float y, float z, float mass)
            { beast.points.push_back({.position = {x, y + height, z}, .positionBefore = {x, y + height, z}, .mass = mass}); };
            add(-0.1f, 0.5f, 0.3f, 3.0f);
            add(0.1f, 0.5f, 0.3f, 3.0f);
            add(-0.1f, 0.5f, -0.2f, 3.0f);
            add(0.1f, 0.5f, -0.2f, 3.0f);
            add(0.0f, 0.65f, 0.05f, 3.0f);
            add(0.0f, 0.7f, -0.45f, 2.0f);
            for (std::size_t first = 0; first < 5; ++first)
                for (std::size_t second = first + 1; second < 5; ++second)
                    AddStick(beast, first, second);
            AddStick(beast, 4, 5, 0.9f, 1.0f);
            AddStick(beast, 2, 5, 0.7f, 1.2f);
            AddStick(beast, 3, 5, 0.7f, 1.2f);
            for (std::size_t leg = 0; leg < 4; ++leg)
            {
                const glm::vec3 top = beast.points[leg].position;
                add(top.x, 0.28f, top.z - 0.03f, 1.0f);
                add(top.x, 0.05f, top.z, 0.7f);
                const std::size_t knee = 6 + leg * 2;
                AddStick(beast, leg, knee);
                AddStick(beast, knee, knee + 1);
                AddStick(beast, leg, knee + 1, 0.4f, 1.0f);
            }
            return beast;
        }

        // The largest part by which a stick is out of its limits.
        float FindWorstStretch(const Ragdoll& ragdoll)
        {
            float worst = 0.0f;
            for (const RagdollStick& stick : ragdoll.sticks)
            {
                const float length = glm::distance(ragdoll.points[stick.first].position, ragdoll.points[stick.second].position);
                worst = std::max({worst, (stick.shortest - length) / stick.shortest, (length - stick.longest) / stick.longest});
            }
            return worst;
        }
    }

    TEST(RagdollTests, APointFallsAndLiesOnTheFloor)
    {
        Ragdoll ball;
        ball.points.push_back({.position = {0.0f, 2.0f, 0.0f}, .radius = 0.05f});
        Simulate(ball, MakeFloor(), 0.2f);
        EXPECT_LT(ball.points[0].position.y, 2.0f);
        EXPECT_GT(ball.points[0].position.y, 0.5f);
        EXPECT_FALSE(ball.isAsleep);

        Simulate(ball, MakeFloor(), 2.0f);
        EXPECT_NEAR(ball.points[0].position.y, 0.05f, 0.005f);
        EXPECT_TRUE(ball.isAsleep);
    }

    TEST(RagdollTests, RubbingStopsASlide)
    {
        Ragdoll ball;
        ball.points.push_back({.position = {0.0f, 0.06f, 0.0f}, .velocity = {4.0f, 0.0f, 0.0f}, .radius = 0.05f});
        Simulate(ball, MakeFloor(), 3.0f);

        // v² / (2 friction g) = 0.4 m, a little less for the damping.
        EXPECT_NEAR(ball.points[0].position.x, 0.4f, 0.06f);
        EXPECT_TRUE(ball.isAsleep);
    }

    TEST(RagdollTests, ABoneKeepsItsLengthAndTheHeavyEndMovesLess)
    {
        Ragdoll bone;
        bone.points.push_back({.position = {0.0f, 5.0f, 0.0f}, .mass = 3.0f});
        bone.points.push_back({.position = {2.0f, 5.0f, 0.0f}, .mass = 1.0f});
        bone.sticks.push_back({.first = 0, .second = 1, .shortest = 1.0f, .longest = 1.0f});
        UpdateRagdoll(bone, {}, {.damping = 0.0f, .stepsPerTick = 1, .iterations = 1}, 0.0f, Tick);
        EXPECT_NEAR(bone.points[0].position.x, 0.25f, 1e-4f);
        EXPECT_NEAR(bone.points[1].position.x, 1.25f, 1e-4f);
    }

    TEST(RagdollTests, ALimitHoldsOnlyBeyondIt)
    {
        const auto measure = [](float distance)
        {
            Ragdoll limb;
            limb.points.push_back({.position = {0.0f, 5.0f, 0.0f}});
            limb.points.push_back({.position = {distance, 5.0f, 0.0f}});
            limb.sticks.push_back({.first = 0, .second = 1, .shortest = 0.5f, .longest = 1.0f});
            UpdateRagdoll(limb, {}, {.stepsPerTick = 1}, 0.0f, Tick);
            return glm::distance(limb.points[0].position, limb.points[1].position);
        };
        EXPECT_NEAR(measure(0.3f), 0.5f, 1e-4f);
        EXPECT_NEAR(measure(0.7f), 0.7f, 1e-4f);
        EXPECT_NEAR(measure(1.4f), 1.0f, 1e-4f);
    }

    TEST(RagdollTests, AnEndCaughtBehindAWallComesBack)
    {
        // A bone with its end on the other side of a wall too thick for it: the end comes back to the side of the joint.
        std::vector<World::CollisionBrush> brushes = MakeFloor();
        brushes.push_back(MakeBox({0.5, 0.0, -5.0}, {0.9, 5.0, 5.0}));
        Ragdoll bone;
        bone.points.push_back({.position = {0.2f, 0.5f, 0.0f}, .mass = 3.0f});
        bone.points.push_back({.position = {1.0f, 0.5f, 0.0f}});
        bone.sticks.push_back({.first = 0, .second = 1, .shortest = 0.4f, .longest = 0.4f});
        Simulate(bone, brushes, 3.0f);
        EXPECT_LT(bone.points[1].position.x, 0.5f);
        EXPECT_NEAR(glm::distance(bone.points[0].position, bone.points[1].position), 0.4f, 0.02f);
        EXPECT_TRUE(bone.isAsleep);
    }

    TEST(RagdollTests, ABodyThatNeverRestsFallsAsleepAtLast)
    {
        // Two bones of different lengths between the same points: the rules never agree.
        Ragdoll wedged;
        wedged.points.push_back({.position = {0.0f, 0.1f, 0.0f}});
        wedged.points.push_back({.position = {0.5f, 0.1f, 0.0f}});
        wedged.sticks.push_back({.first = 0, .second = 1, .shortest = 0.3f, .longest = 0.3f});
        wedged.sticks.push_back({.first = 0, .second = 1, .shortest = 0.8f, .longest = 0.8f});
        Simulate(wedged, MakeFloor(), 10.5f);
        EXPECT_TRUE(wedged.isAsleep);
    }

    TEST(RagdollTests, APieceSwingsOnlyToItsLimits)
    {
        // A leg hanging down from a body of three points: forwards is -Z, the right +X.
        const auto swing = [](const glm::vec3& way)
        {
            Ragdoll leg;
            leg.points.push_back({.position = {0.0f, 5.0f, 0.0f}, .mass = 5.0f});
            leg.points.push_back({.position = {0.3f, 5.0f, 0.0f}, .mass = 5.0f});
            leg.points.push_back({.position = {0.0f, 5.0f, 0.4f}, .mass = 5.0f});
            leg.points.push_back({.position = glm::vec3(0.0f, 5.0f, 0.0f) + glm::normalize(way) * 0.3f});
            const std::vector<RagdollPoint> before = leg.points;
            RagdollPiece body{.first = 0, .second = 1, .frame = {0, 1, 2}};
            body.standingFrame = CalculatePieceFrame(before[0].position, before[1].position, before[2].position);
            leg.pieces.push_back(body);
            leg.pieces.push_back({.first = 0,
                                  .second = 3,
                                  .parent = 0,
                                  .forward = 0.8f,
                                  .backward = 0.1f,
                                  .left = 0.2f,
                                  .right = 0.5f,
                                  .points = {3},
                                  .parentPoints = {1, 2}});
            RelaxRagdoll(leg);

            // The joint gives the whole no speed: the middle of all the mass stays.
            glm::vec3 moved(0.0f);
            for (std::size_t point = 0; point < before.size(); ++point)
                moved += (leg.points[point].position - before[point].position) * before[point].mass;
            EXPECT_LT(glm::length(moved), 1e-3f);
            return MeasurePieceSwing(leg, 1);
        };

        // Inside its limits it stays as it is; beyond them it comes back to them.
        EXPECT_NEAR(swing({0.0f, -1.0f, -0.5f}).x, std::atan(0.5f), 1e-3f);
        EXPECT_NEAR(swing({0.0f, -1.0f, -3.0f}).x, 0.8f, 5e-3f);
        EXPECT_NEAR(swing({0.0f, -1.0f, 2.0f}).x, -0.1f, 5e-3f);
        EXPECT_NEAR(swing({2.0f, -1.0f, 0.0f}).y, 0.5f, 5e-3f);
        EXPECT_NEAR(swing({-2.0f, -1.0f, 0.0f}).y, -0.2f, 5e-3f);
    }

    TEST(RagdollTests, ABodyFallsLimpAndFallsAsleep)
    {
        const std::vector<World::CollisionBrush> floor = MakeFloor();
        Ragdoll beast = MakeBeast(0.5f);
        PushRagdoll(beast, beast.points[2].position, {3.0f, 1.0f, 0.0f}, 1.0f);
        Simulate(beast, floor, 8.0f);

        EXPECT_TRUE(beast.isAsleep);
        EXPECT_LT(FindWorstStretch(beast), 0.05f);
        for (const RagdollPoint& point : beast.points)
        {
            EXPECT_GE(point.position.y, point.radius - 0.001f);
            EXPECT_LT(point.position.y, 0.4f);
        }
    }

    TEST(RagdollTests, AFastBodyDoesNotGoThroughAWall)
    {
        std::vector<World::CollisionBrush> room = MakeFloor();
        room.push_back(MakeBox({1.0, 0.0, -5.0}, {1.05, 4.0, 5.0}));
        Ragdoll beast = MakeBeast(0.2f);
        PushRagdoll(beast, beast.points[4].position, {60.0f, 5.0f, 0.0f}, 5.0f);
        Simulate(beast, room, 3.0f);
        for (const RagdollPoint& point : beast.points)
            EXPECT_LE(point.position.x, 1.0f - point.radius + 0.001f);
    }

    TEST(RagdollTests, ABodyComesToRestOnSteps)
    {
        std::vector<World::CollisionBrush> stairs = MakeFloor();
        for (int step = 0; step < 6; ++step)
            stairs.push_back(MakeBox({-10.0, 0.0, -0.3 * step - 0.3}, {10.0, 0.18 * (step + 1), -0.3 * step}));
        Ragdoll beast = MakeBeast(1.3f);
        for (RagdollPoint& point : beast.points)
            point.position.z -= 0.9f;
        Simulate(beast, stairs, 10.0f);
        EXPECT_TRUE(beast.isAsleep);
        EXPECT_LT(FindWorstStretch(beast), 0.1f);
    }

    TEST(RagdollTests, APushMovesTheNearPointsAndWakesTheBody)
    {
        Ragdoll pair;
        pair.points.push_back({.position = {0.0f, 1.0f, 0.0f}});
        pair.points.push_back({.position = {2.0f, 1.0f, 0.0f}});
        pair.isAsleep = true;
        PushRagdoll(pair, {0.5f, 1.0f, 0.0f}, {0.0f, 0.0f, 4.0f}, 1.0f);
        EXPECT_FALSE(pair.isAsleep);
        EXPECT_FLOAT_EQ(pair.points[0].velocity.z, 2.0f);
        EXPECT_FLOAT_EQ(pair.points[1].velocity.z, 0.0f);
    }

    TEST(RagdollTests, APawInTheFloorIsPulledOut)
    {
        Ragdoll ragdoll;
        ragdoll.points.push_back({.position = {0.3f, -0.2f, 0.0f}, .radius = 0.05f});
        FreeRagdoll(ragdoll, MakeFloor(), {0.0f, 0.5f, 0.0f});
        EXPECT_GE(ragdoll.points[0].position.y, 0.05f);
        EXPECT_EQ(ragdoll.points[0].position, ragdoll.points[0].positionBefore);
    }

    TEST(RagdollTests, ASleepingBodyStaysWhereItIs)
    {
        Ragdoll ball;
        ball.points.push_back({.position = {0.0f, 2.0f, 0.0f}});
        ball.isAsleep = true;
        Simulate(ball, MakeFloor(), 1.0f);
        EXPECT_FLOAT_EQ(ball.points[0].position.y, 2.0f);
    }
}
