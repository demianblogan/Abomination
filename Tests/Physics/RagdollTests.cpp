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
                beast.bends.push_back({.root = leg, .middle = knee, .end = knee + 1, .back = 0, .front = 2});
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

    TEST(RagdollTests, AKneeBendsOnlyOneWay)
    {
        // The hip above, the paw below, the knee behind them; front is +X.
        const auto findKnee = [](bool isBackwards)
        {
            Ragdoll leg;
            leg.points.push_back({.position = {0.0f, 5.5f, 0.0f}});
            leg.points.push_back({.position = {-0.1f, 5.25f, 0.0f}});
            leg.points.push_back({.position = {0.0f, 5.0f, 0.0f}});
            leg.points.push_back({.position = {-0.5f, 5.5f, 0.0f}});
            leg.bends.push_back({.root = 0, .middle = 1, .end = 2, .back = 3, .front = 0, .isBackwards = isBackwards});
            UpdateRagdoll(leg, {}, {.stepsPerTick = 1}, 0.0f, Tick);
            return leg.points[1].position.x - leg.points[0].position.x;
        };
        EXPECT_NEAR(findKnee(false), 0.0f, 0.01f);
        EXPECT_NEAR(findKnee(true), -0.1f, 1e-4f);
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
