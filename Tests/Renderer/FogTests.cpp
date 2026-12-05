#include "Renderer/Fog.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

namespace Abomination::Renderer
{
    namespace
    {
        // Half of a surface is left after 40 m at the base height; the fog halves every 8 m higher.
        const Fog Haze{.density = std::numbers::ln2_v<float> / 40.0f,
                       .heightFalloff = std::numbers::ln2_v<float> / 8.0f,
                       .baseHeight = 0.0f};
    }

    TEST(Fog, NoFogHidesNothing)
    {
        EXPECT_FLOAT_EQ(CalculateFogTransmittance(Fog{}, 1000.0f, 0.0f, 0.0f), 1.0f);
    }

    TEST(Fog, HalfIsSeenAtItsDistanceOnTheGround)
    {
        EXPECT_NEAR(CalculateFogTransmittance(Haze, 40.0f, 0.0f, 0.0f), 0.5f, 1e-5f);
        EXPECT_NEAR(CalculateFogTransmittance(Haze, 80.0f, 0.0f, 0.0f), 0.25f, 1e-5f);
    }

    TEST(Fog, ThinnerHigherUp)
    {
        // 8 m up the fog is half as dense: the same way along it hides half as much (in the exponent).
        const float onTheGround = CalculateFogTransmittance(Haze, 40.0f, 0.0f, 0.0f);
        const float higherUp = CalculateFogTransmittance(Haze, 40.0f, 8.0f, 8.0f);
        EXPECT_NEAR(std::log(higherUp), std::log(onTheGround) / 2.0f, 1e-5f);

        // Looking up from the ground through thinning fog hides less than looking along the ground.
        EXPECT_GT(CalculateFogTransmittance(Haze, 40.0f, 0.0f, 20.0f), onTheGround);
    }

    TEST(Fog, SameBothWays)
    {
        // The fog between two points does not depend on which of them the eyes are at.
        EXPECT_NEAR(CalculateFogTransmittance(Haze, 30.0f, 2.0f, 12.0f), CalculateFogTransmittance(Haze, 30.0f, 12.0f, 2.0f),
                    1e-5f);
    }
}
