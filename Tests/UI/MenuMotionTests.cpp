#include "UI/MenuMotion.h"

#include <gtest/gtest.h>

namespace Abomination::UI
{
    TEST(MenuMotion, NothingIsSeenBeforeTheFirstDelay)
    {
        MenuMotion motion;
        motion.Start();

        motion.Update(MenuMotion::FirstDelay - 0.01f);

        EXPECT_FLOAT_EQ(motion.GetReveal(0), 0.0f);
    }

    TEST(MenuMotion, ItemsAppearOneAfterAnother)
    {
        MenuMotion motion;
        motion.Start();

        // The first item has fully appeared, the second is a stagger behind, the last has not begun.
        motion.Update(MenuMotion::FirstDelay + MenuMotion::RevealDuration);

        EXPECT_FLOAT_EQ(motion.GetReveal(0), 1.0f);
        EXPECT_GT(motion.GetReveal(1), 0.0f);
        EXPECT_LT(motion.GetReveal(1), 1.0f);
        EXPECT_FLOAT_EQ(motion.GetReveal(4), 0.0f);
    }

    TEST(MenuMotion, ItemsOfALongPageAppearQuicker)
    {
        MenuMotion motion;
        motion.Start(MenuPage::Letters, 0.0f, 0.01f);
        motion.Update(MenuMotion::RevealDuration + 0.16f + 0.001f);
        EXPECT_FLOAT_EQ(motion.GetReveal(16), 1.0f);
    }

    TEST(MenuMotion, PressCountsAfterItsPulse)
    {
        MenuMotion motion;
        motion.Start();
        motion.Update(2.0f);

        motion.Press(3);
        motion.Update(MenuMotion::PressDuration * 0.5f);

        EXPECT_FALSE(motion.TakePressed().has_value());
        EXPECT_NEAR(motion.GetPulse(3), 1.0f, 1e-4f);
        EXPECT_FLOAT_EQ(motion.GetPulse(2), 0.0f);
        EXPECT_FALSE(motion.CanPress());

        motion.Update(MenuMotion::PressDuration * 0.5f);

        EXPECT_EQ(motion.TakePressed(), 3);
        EXPECT_FALSE(motion.TakePressed().has_value());
        EXPECT_TRUE(motion.CanPress());
    }

    TEST(MenuMotion, SecondPressDuringPulseIsIgnored)
    {
        MenuMotion motion;
        motion.Start();
        motion.Update(2.0f);

        motion.Press(0);
        motion.Press(4);
        motion.Update(MenuMotion::PressDuration);

        EXPECT_EQ(motion.TakePressed(), 0);
    }

    TEST(MenuMotion, PageFadesOutThenNextAppearsWithoutWaiting)
    {
        MenuMotion motion;
        motion.Start();
        motion.Update(2.0f);

        motion.GoTo(MenuPage::Play);
        motion.Update(MenuMotion::LeaveDuration * 0.5f);

        EXPECT_EQ(motion.GetPage(), MenuPage::Main);
        EXPECT_NEAR(motion.GetReveal(0), 0.5f, 1e-4f);
        EXPECT_FALSE(motion.CanPress());

        motion.Update(MenuMotion::LeaveDuration * 0.5f);
        EXPECT_EQ(motion.GetPage(), MenuPage::Play);
        EXPECT_FLOAT_EQ(motion.GetReveal(0), 0.0f);

        motion.Update(MenuMotion::RevealDuration);
        EXPECT_FLOAT_EQ(motion.GetReveal(0), 1.0f);
        EXPECT_TRUE(motion.CanPress());
    }

    TEST(MenuMotion, StartGoesBackToTheFirstPage)
    {
        MenuMotion motion;
        motion.Start();
        motion.GoTo(MenuPage::Play);
        motion.Update(1.0f);

        motion.Start();

        EXPECT_EQ(motion.GetPage(), MenuPage::Main);
        EXPECT_FLOAT_EQ(motion.GetReveal(0), 0.0f);
    }
}
