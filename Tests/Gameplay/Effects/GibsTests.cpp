#include "Gameplay/Effects/Gibs.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace Abomination::Gameplay
{
    TEST(GibsTests, ABodyBurstsUpCloseOrByBlowsAsItLies)
    {
        const GibSettings settings;

        // Killed from afar with a lot of damage left over: it dies whole.
        EXPECT_FALSE(DoesBodyBurst(Health{.current = 0.0f, .overkill = 1000.0f}, false, settings));

        // Killed, or hit when dead, from very near.
        EXPECT_TRUE(DoesBodyBurst(Health{.current = 0.0f, .isTornApart = true}, false, settings));
        EXPECT_TRUE(DoesBodyBurst(Health{.current = 0.0f, .isTornApart = true}, true, settings));

        // Lying there, by enough blows.
        EXPECT_FALSE(DoesBodyBurst(Health{.current = 0.0f, .overkill = settings.burstDamage - 1.0f}, true, settings));
        EXPECT_TRUE(DoesBodyBurst(Health{.current = 0.0f, .overkill = settings.burstDamage}, true, settings));
    }

    TEST(GibsTests, ThePartsFlyAwayFromTheWoundAndOnWithTheShot)
    {
        const GibSettings settings;
        Core::Random random(7);
        const GibBurst burst{.wound = {0.0f, 0.5f, 0.0f}, .shot = {1.0f, 0.0f, 0.0f}};

        // On average over many bursts; a single one strays.
        const auto average = [&](const glm::vec3& place, float lightness)
        {
            glm::vec3 sum(0.0f);
            for (int count = 0; count < 500; ++count)
                sum += CalculateGibVelocity(burst, place, lightness, settings, random);
            return sum / 500.0f;
        };
        const glm::vec3 left = average({0.0f, 0.5f, -0.4f}, 1.0f);
        const glm::vec3 right = average({0.0f, 0.5f, 0.4f}, 1.0f);
        EXPECT_LT(left.z, -1.0f);
        EXPECT_GT(right.z, 1.0f);
        EXPECT_GT(left.x, 2.0f);
        EXPECT_GT(left.y, 1.0f);

        // A heavy part is slower, and no two bursts are alike.
        EXPECT_LT(glm::length(average({0.0f, 0.5f, 0.4f}, 0.5f)), glm::length(right) * 0.7f);
        EXPECT_GT(glm::distance(CalculateGibVelocity(burst, {0.2f, 0.5f, 0.0f}, 1.0f, settings, random),
                                CalculateGibVelocity(burst, {0.2f, 0.5f, 0.0f}, 1.0f, settings, random)), 0.1f);
    }

    TEST(GibsTests, TheThinAxisIsTheShortestSide)
    {
        EXPECT_EQ(FindThinAxis({0.1f, 0.2f, 0.3f}), glm::vec3(1.0f, 0.0f, 0.0f));
        EXPECT_EQ(FindThinAxis({0.3f, 0.1f, 0.2f}), glm::vec3(0.0f, 1.0f, 0.0f));
        EXPECT_EQ(FindThinAxis({0.3f, 0.2f, 0.1f}), glm::vec3(0.0f, 0.0f, 1.0f));
    }

    TEST(GibsTests, APartTurnsOntoItsFlatSide)
    {
        const glm::vec3 thinAxis(1.0f, 0.0f, 0.0f);
        const glm::vec3 normal(0.0f, 1.0f, 0.0f);

        // Standing on its edge: a step turns it by no more than it may, enough steps lay it flat, and there it stays.
        const glm::quat start = glm::angleAxis(0.3f, glm::vec3(0.0f, 0.0f, 1.0f));
        const float before = std::acos(glm::dot(start * thinAxis, normal));
        glm::quat rotation = TurnToLie(start, thinAxis, normal, 0.1f);
        EXPECT_NEAR(std::acos(glm::dot(rotation * thinAxis, normal)), before - 0.1f, 1e-3f);
        for (int step = 0; step < 20; ++step)
            rotation = TurnToLie(rotation, thinAxis, normal, 0.1f);
        EXPECT_NEAR(glm::dot(rotation * thinAxis, normal), 1.0f, 1e-4f);
    }

    TEST(GibsTests, APartLiesOnTheNearerSide)
    {
        // Its axis points mostly down: it ends pointing down, not turned over.
        const glm::vec3 thinAxis(0.0f, 1.0f, 0.0f);
        const glm::vec3 normal(0.0f, 1.0f, 0.0f);
        const glm::quat start = glm::angleAxis(2.8f, glm::vec3(1.0f, 0.0f, 0.0f));
        const glm::quat rotation = TurnToLie(start, thinAxis, normal, 10.0f);
        EXPECT_NEAR(glm::dot(rotation * thinAxis, normal), -1.0f, 1e-4f);
    }
}
