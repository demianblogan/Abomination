#include "Gameplay/Camera/StickLook.h"

#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    TEST(StickLook, StickAtRestDoesNotTurn)
    {
        StickLook look;
        EXPECT_EQ(UpdateStickLook(look, {0.0f, 0.0f}, 0.1f), glm::vec2(0.0f));
    }

    TEST(StickLook, SmallPushTurnsFinely)
    {
        StickLook look;
        const float half = UpdateStickLook(look, {0.0f, 0.5f}, 0.1f).y;
        const float full = UpdateStickLook(look, {0.0f, 1.0f}, 0.1f).y;
        EXPECT_NEAR(full, look.settings.pitchSpeed * 0.1f, 1e-5f);
        EXPECT_NEAR(half, full * 0.25f, 1e-5f);
    }

    TEST(StickLook, TurnDependsOnTimeNotOnFrames)
    {
        StickLook look;
        const float oneFrame = UpdateStickLook(look, {0.5f, 0.0f}, 0.1f).x;
        float manyFrames = 0.0f;
        for (int frame = 0; frame < 10; ++frame)
            manyFrames += UpdateStickLook(look, {0.5f, 0.0f}, 0.01f).x;
        EXPECT_NEAR(oneFrame, manyFrames, 1e-5f);
    }

    TEST(StickLook, HeldAtTheEdgeTurnsFasterUntilLetGo)
    {
        StickLook look;
        const float first = UpdateStickLook(look, {1.0f, 0.0f}, 0.01f).x;
        for (int frame = 0; frame < 100; ++frame)
            static_cast<void>(UpdateStickLook(look, {1.0f, 0.0f}, 0.01f));
        EXPECT_NEAR(UpdateStickLook(look, {1.0f, 0.0f}, 0.01f).x, first * look.settings.boost, 1e-5f);

        static_cast<void>(UpdateStickLook(look, {0.0f, 0.0f}, 0.01f));
        EXPECT_NEAR(UpdateStickLook(look, {1.0f, 0.0f}, 0.01f).x, first, 1e-5f);
    }
}
