#include "Gameplay/Weapons/Crosshair.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace Abomination::Gameplay
{
    TEST(Crosshair, PelletOffsetIsAPartOfTheSpreadRadius)
    {
        // Looking along -Z with +Y up: right is +X. A pellet 2 degrees to the right in a cone of 4 is halfway to the edge
        // (tan 2 / tan 4, almost exactly a half).
        const glm::vec3 forward(0.0f, 0.0f, -1.0f);
        const glm::vec3 up(0.0f, 1.0f, 0.0f);
        const float two = glm::radians(2.0f);
        const glm::vec2 right =
            CalculatePelletSpreadOffset({std::sin(two), 0.0f, -std::cos(two)}, forward, up, glm::radians(4.0f));
        EXPECT_NEAR(right.x, std::tan(two) / std::tan(glm::radians(4.0f)), 1e-4f);
        EXPECT_NEAR(right.y, 0.0f, 1e-5f);

        // Up in the world is up on the screen: a negative y (the screen's y goes down).
        const glm::vec2 high =
            CalculatePelletSpreadOffset({0.0f, std::sin(two), -std::cos(two)}, forward, up, glm::radians(4.0f));
        EXPECT_LT(high.y, -0.49f);

        // Straight ahead is the middle; the edge of the cone is the edge of the circle.
        EXPECT_NEAR(glm::length(CalculatePelletSpreadOffset(forward, forward, up, glm::radians(4.0f))), 0.0f, 1e-6f);
        const float four = glm::radians(4.0f);
        EXPECT_NEAR(CalculatePelletSpreadOffset({-std::sin(four), 0.0f, -std::cos(four)}, forward, up, four).x, -1.0f, 1e-4f);
    }

    TEST(Crosshair, SpreadAsWideAsHalfTheViewReachesTheTopEdge)
    {
        // A cone as wide as half the field of view touches the top edge of the screen: half the screen height.
        EXPECT_NEAR(CalculateSpreadRadiusOnScreen(glm::radians(30.0f), glm::radians(60.0f), 1080.0f), 540.0f, 0.01f);
    }

    TEST(Crosshair, ShotgunSpreadGivesSmallCircle)
    {
        // 4 degrees at 60 degrees on 1080 pixels: tan(4) / tan(30) * 540, about 65 pixels.
        EXPECT_NEAR(CalculateSpreadRadiusOnScreen(glm::radians(4.0f), glm::radians(60.0f), 1080.0f), 65.4f, 0.1f);
    }

    TEST(Crosshair, WiderFieldOfViewShrinksTheCircle)
    {
        const float narrow = CalculateSpreadRadiusOnScreen(glm::radians(4.0f), glm::radians(60.0f), 1080.0f);
        const float wide = CalculateSpreadRadiusOnScreen(glm::radians(4.0f), glm::radians(90.0f), 1080.0f);

        EXPECT_LT(wide, narrow);
    }
}
