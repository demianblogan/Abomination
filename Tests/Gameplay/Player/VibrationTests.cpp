#include "Gameplay/Player/Vibration.h"

#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    TEST(Vibration, NothingHappensNothingVibrates)
    {
        Vibration vibration;
        const VibrationLevels levels = UpdateVibration(vibration, 0.016f);
        EXPECT_EQ(levels.heavy, 0.0f);
        EXPECT_EQ(levels.light, 0.0f);
    }

    TEST(Vibration, StartsStrongDiesAwayAndEnds)
    {
        Vibration vibration;
        vibration.strengths[static_cast<std::size_t>(VibrationEvent::ShotgunShot)] = 0.5f;
        vibration.isTried = true;
        StartVibration(vibration, VibrationEvent::ShotgunShot);
        EXPECT_NEAR(UpdateVibration(vibration, 0.2f).heavy, 0.5f, 1e-5f);
        const float later = UpdateVibration(vibration, 0.2f).heavy;
        EXPECT_GT(later, 0.0f);
        EXPECT_LT(later, 0.5f);
        EXPECT_TRUE(vibration.isTried);
        EXPECT_EQ(UpdateVibration(vibration, 0.2f).heavy, 0.0f);
        EXPECT_FALSE(vibration.isTried);
    }

    // The author's wish: the blow of the axe is weaker than the shot.
    TEST(Vibration, AxeIsWeakerThanTheShotgun)
    {
        Vibration vibration;
        StartVibration(vibration, VibrationEvent::AxeHit);
        const VibrationLevels axe = UpdateVibration(vibration, 0.0f);
        StopVibration(vibration);
        StartVibration(vibration, VibrationEvent::ShotgunShot);
        const VibrationLevels shot = UpdateVibration(vibration, 0.0f);
        EXPECT_LT(axe.heavy, shot.heavy);
        EXPECT_LT(axe.light, shot.light);
    }

    // In the pause menu its steps are felt; the blow before the pause waits and goes on after it.
    TEST(Vibration, OnlyTheMenusAreFeltWhilePaused)
    {
        Vibration vibration;
        StartVibration(vibration, VibrationEvent::Death);
        EXPECT_EQ(UpdateVibration(vibration, 0.5f, true).heavy, 0.0f);
        StartVibration(vibration, VibrationEvent::MenuMove);
        const VibrationLevels tick = UpdateVibration(vibration, 0.2f, true);
        EXPECT_GT(tick.light, 0.0f);
        EXPECT_LT(tick.light, 0.5f);
        EXPECT_EQ(UpdateVibration(vibration, 0.2f, true).light, 0.0f);
        EXPECT_EQ(UpdateVibration(vibration, 0.0f).heavy, 1.0f);
    }

    // The author's wish: choosing an item is felt a little stronger than going to it; both are felt in the pause menu.
    TEST(Vibration, MenuPressIsStrongerThanAMenuMove)
    {
        Vibration vibration;
        StartVibration(vibration, VibrationEvent::MenuMove);
        const VibrationLevels move = UpdateVibration(vibration, 0.0f, true);
        StopVibration(vibration);
        StartVibration(vibration, VibrationEvent::MenuPress);
        const VibrationLevels press = UpdateVibration(vibration, 0.0f, true);
        EXPECT_GT(press.heavy, move.heavy);
        EXPECT_GT(press.light, move.light);
    }

    TEST(Vibration, TheStrongestIsFeltAndNeverMoreThanTheMotorsCan)
    {
        Vibration vibration;
        StartVibration(vibration, VibrationEvent::Landing, 0.5f);
        StartVibration(vibration, VibrationEvent::Death, 3.0f);
        EXPECT_EQ(UpdateVibration(vibration, 0.0f).heavy, 1.0f);

        StopVibration(vibration);
        EXPECT_EQ(UpdateVibration(vibration, 0.0f).heavy, 0.0f);
    }
}
