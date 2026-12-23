#include "Gameplay/Player/Footsteps.h"
#include "World/CollisionBrush.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <vector>

namespace Abomination::Gameplay
{
    TEST(Footsteps, TwoStepsInAWholeSwingAtAnyFrameRate)
    {
        constexpr float WholeSwing = 2.0f * std::numbers::pi_v<float>;
        for (const float step : {0.05f, 0.15f, 0.3f, 0.7f})
        {
            int landed = 0;
            float phase = 0.0f;
            const int count = static_cast<int>(std::round(10.0f * WholeSwing / step));
            for (int index = 0; index < count; ++index)
            {
                const float next = std::fmod(phase + step, WholeSwing);
                landed += HasFootLanded(phase, next) ? 1 : 0;
                phase = next;
            }
            EXPECT_NEAR(landed, 20, 1) << step;
        }
    }

    TEST(Footsteps, NoStepWhileStanding)
    {
        for (float phase = 0.0f; phase < 6.2f; phase += 0.1f)
            EXPECT_FALSE(HasFootLanded(phase, phase));
    }

    TEST(Footsteps, TheGroundIsWhatIsRightUnderTheFeet)
    {
        // Stone everywhere, and a pier of wood over it east of x = 5, its top half a meter higher.
        std::vector<World::CollisionBrush> brushes = {World::CreateBoxCollisionBrush({0.0, -1.0, 0.0}, {50.0, 1.0, 50.0}),
                                                      World::CreateBoxCollisionBrush({10.0, 0.4, 0.0}, {5.0, 0.1, 5.0})};
        brushes[1].planeSurfaces.assign(brushes[1].planes.size(), World::Surface::Wood);
        const World::BrushSet walls{brushes};

        EXPECT_EQ(FindGroundSurface(walls, {0.0f, 0.0f, 0.0f}), World::Surface::Stone);
        EXPECT_EQ(FindGroundSurface(walls, {10.0f, 0.5f, 0.0f}), World::Surface::Wood);
        // Over the edge of the world, or high in the air: nothing.
        EXPECT_FALSE(FindGroundSurface(walls, {60.0f, 0.0f, 0.0f}).has_value());
        EXPECT_FALSE(FindGroundSurface(walls, {0.0f, 3.0f, 0.0f}).has_value());
    }

    TEST(Footsteps, FasterIsLouder)
    {
        EXPECT_EQ(CalculateStepVolume(0.5f, 7.0f), 0.0f);
        EXPECT_GT(CalculateStepVolume(3.0f, 7.0f), 0.5f);
        EXPECT_LT(CalculateStepVolume(3.0f, 7.0f), CalculateStepVolume(6.0f, 7.0f));
        EXPECT_FLOAT_EQ(CalculateStepVolume(7.0f, 7.0f), 1.0f);
        EXPECT_FLOAT_EQ(CalculateStepVolume(20.0f, 7.0f), 1.0f);
    }
}
