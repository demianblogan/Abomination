#include "Gameplay/Effects/Crows.h"
#include "World/CollisionBrush.h"
#include "World/CollisionTrace.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        constexpr glm::vec3 Eyes{0.0f, 1.7f, 0.0f};
        constexpr glm::vec3 Look{1.0f, 0.0f, 0.0f};
        constexpr float Step = 1.0f / 60.0f;

        // A town: a wide floor, a house and a tower 30 m high (its top the highest place), under a sky 80 m up.
        std::vector<World::CollisionBrush> MakeTown()
        {
            std::vector<World::CollisionBrush> town = {
                World::CreateBoxCollisionBrush({0.0, -1.0, 0.0}, {200.0, 1.0, 200.0}),
                World::CreateBoxCollisionBrush({-30.0, 5.0, 20.0}, {8.0, 5.0, 8.0}),
                World::CreateBoxCollisionBrush({60.0, 15.0, 10.0}, {3.0, 15.0, 3.0}),
                World::CreateBoxCollisionBrush({0.0, 81.0, 0.0}, {200.0, 1.0, 200.0})};
            town.back().isSkyFace.assign(6, true);
            return town;
        }
    }

    TEST(Crows, HighestPlaceIsTheTopOfTheTowerNotTheSky)
    {
        const std::vector<World::CollisionBrush> town = MakeTown();
        const std::optional<glm::vec3> place = FindHighestPlace(town);
        ASSERT_TRUE(place.has_value());
        EXPECT_FLOAT_EQ(place->x, 60.0f);
        EXPECT_FLOAT_EQ(place->y, 30.0f);
        EXPECT_FLOAT_EQ(place->z, 10.0f);
        EXPECT_FALSE(FindHighestPlace({}).has_value());
    }

    TEST(Crows, FlockStaysOverTheTowerWhereverThePlayerGoes)
    {
        const std::vector<World::CollisionBrush> town = MakeTown();
        Crows crows;
        crows.settings.largestGroup = 0;
        for (int frame = 0; frame < 60 * 30; ++frame)
        {
            const float time = static_cast<float>(frame) * Step;
            UpdateCrows(crows, town, Eyes + glm::vec3(-time, 0.0f, 0.0f), Look, time, Step);
            ASSERT_EQ(crows.flock.size(), static_cast<std::size_t>(crows.settings.count));
            for (const Crow& crow : crows.flock)
            {
                const glm::vec2 fromTower(crow.position.x - 60.0f, crow.position.z - 10.0f);
                EXPECT_LT(glm::length(fromTower), crows.settings.largestCircle + 5.0f);
                EXPECT_GT(crow.position.y, 30.0f + crows.settings.lowestHeight - 0.01f);
            }
        }
        EXPECT_TRUE(crows.passing.empty());
    }

    TEST(Crows, MoveSmoothlyTheWayTheyLook)
    {
        Crows crows;
        UpdateCrows(crows, {}, Eyes, Look, 0.0f, Step);
        const std::vector<Crow> before = crows.flock;
        UpdateCrows(crows, {}, Eyes, Look, Step, Step);
        for (std::size_t index = 0; index < before.size(); ++index)
        {
            const glm::vec3 step = crows.flock[index].position - before[index].position;
            // Its haste (up to 1.2) and the push of a gust on top of its own speed.
            EXPECT_LT(glm::length(step), crows.settings.speed * 2.0f * Step);
            EXPECT_GT(glm::dot(step, crows.flock[index].forward), 0.0f);
        }
    }

    TEST(Crows, ClimbOverARoofInTheirWay)
    {
        // Beside the tower, on the circle of the crow, a house higher than it flies.
        std::vector<World::CollisionBrush> town = MakeTown();
        town.push_back(World::CreateBoxCollisionBrush({60.0, 14.0, 25.0}, {4.0, 14.0, 4.0}));
        Crows crows;
        crows.settings.count = 1;
        crows.settings.largestGroup = 0;
        crows.settings.smallestCircle = crows.settings.largestCircle = 15.0f;
        crows.settings.lowestHeight = crows.settings.highestHeight = -9.0f; // 21 m, the house is 28 m high.
        float highest = 0.0f;
        for (int frame = 0; frame < 60 * 60; ++frame)
        {
            UpdateCrows(crows, town, Eyes, Look, static_cast<float>(frame) * Step, Step);
            highest = std::max(highest, crows.flock[0].position.y);
        }
        EXPECT_GT(highest, 26.0f);
        EXPECT_LT(highest, 45.0f);
    }

    TEST(Crows, PassingOnesCrossTheSkyOnAWindingWayAndGo)
    {
        const std::vector<World::CollisionBrush> town = MakeTown();

        // Many ways, the same at every run: about one in thirty begins behind the tower.
        for (std::uint32_t seed = 1; seed <= 100; ++seed)
        {
            SCOPED_TRACE(seed);
            Crows crows;
            crows.random = Core::Random(seed);
            crows.settings.count = 0;
            crows.settings.shortestPause = crows.settings.longestPause = 1000.0f; // Only one flies.
            crows.settings.largestGroup = 1;
            crows.secondsToPass = 0.0f;
            crows.middle = FindHighestPlace(town); // A level already begun: nothing is flown ahead.
            UpdateCrows(crows, town, Eyes, Look, 0.0f, Step);
            ASSERT_EQ(crows.passing.size(), 1u);

            // It comes out of the player's sight, far away: from the side or from behind, or from behind the tower.
            const glm::vec3 start = crows.passing[0].crow.position;
            EXPECT_GT(glm::distance(start, Eyes), 50.0f);
            const bool isAside = glm::dot(glm::normalize(start - Eyes), Look) < 0.45f;
            const bool isBehindTower = World::TraceBox(World::CollisionWorld(town), glm::dvec3(Eyes), glm::dvec3(start),
                                                       glm::dvec3(0.0)).fraction < 1.0;
            EXPECT_TRUE(isAside || isBehindTower);

            glm::vec3 end = start;
            float wayLength = 0.0f;
            for (int frame = 1; frame < 60 * 90 && !crows.passing.empty(); ++frame)
            {
                UpdateCrows(crows, town, Eyes, Look, static_cast<float>(frame) * Step, Step);
                if (crows.passing.empty())
                    break;
                const glm::vec3 position = crows.passing[0].crow.position;
                EXPECT_LT(glm::distance(position, end), crows.settings.passingSpeed * 2.0f * Step);
                EXPECT_GT(position.y, 8.0f);
                wayLength += glm::distance(position, end);
                end = position;
            }
            EXPECT_TRUE(crows.passing.empty());

            // From somewhere to somewhere else, and not straight.
            EXPECT_GT(glm::distance(start, end), 60.0f);
            EXPECT_GT(wayLength, glm::distance(start, end) * 1.01f);
        }
    }

    TEST(Crows, WingsAreMirroredAndBeat)
    {
        Crow crow;
        crow.stroke = 1.5f;
        const auto raised = CalculateCrowQuads(crow, 1.0f);
        crow.stroke = 4.6f;
        const auto lowered = CalculateCrowQuads(crow, 1.0f);

        // The outer parts of the wings: up in one half of the stroke, down in the other, the same on both sides.
        EXPECT_GT(raised[3].center.y, 0.1f);
        EXPECT_LT(lowered[3].center.y, -0.1f);
        EXPECT_NEAR(raised[3].center.y, raised[5].center.y, 1e-4f);
        EXPECT_NEAR(raised[3].center.x, -raised[5].center.x, 1e-4f);
    }

    TEST(Crows, LeanLowersTheWingOnTheInsideOfTheTurn)
    {
        // Forward is -z, so its right is +x: leaning to the right, the right wing is the lower one.
        Crow crow;
        crow.beating = 0.0f;
        crow.lean = 0.5f;
        const auto quads = CalculateCrowQuads(crow, 1.0f);
        EXPECT_GT(quads[3].center.x, 0.0f);
        EXPECT_LT(quads[3].center.y, quads[5].center.y);
    }
}
