#include "Application/ScreenFlow.h"

#include <gtest/gtest.h>

namespace Abomination
{
    TEST(ScreenFlow, TheFirstScreenBeginsOnceFromBlack)
    {
        ScreenFlow flow(GameScreen::MainMenu);

        EXPECT_EQ(flow.TakeBegunScreen(), GameScreen::MainMenu);
        EXPECT_EQ(flow.TakeBegunScreen(), std::nullopt);
        EXPECT_FLOAT_EQ(flow.GetDarkness(), 1.0f);
    }

    TEST(ScreenFlow, AMeasuringRunSeesItsFirstScreenAtOnce)
    {
        ScreenFlow flow(GameScreen::Level, false);

        EXPECT_EQ(flow.TakeBegunScreen(), GameScreen::Level);
        EXPECT_FLOAT_EQ(flow.GetDarkness(), 0.0f);
    }

    TEST(ScreenFlow, TheScreenComesOutOfTheDark)
    {
        ScreenFlow flow(GameScreen::MainMenu);

        // Halfway through the fade in the smooth curve is exactly at the middle too.
        flow.Update(ScreenFadeInDuration / 2.0f);
        EXPECT_NEAR(flow.GetDarkness(), 0.5f, 1e-5f);

        flow.Update(ScreenFadeInDuration);
        EXPECT_FLOAT_EQ(flow.GetDarkness(), 0.0f);
    }

    TEST(ScreenFlow, TheNextScreenBeginsAtFullBlack)
    {
        ScreenFlow flow(GameScreen::MainMenu);
        (void)flow.TakeBegunScreen();
        flow.Update(ScreenFadeInDuration);

        EXPECT_TRUE(flow.GoTo(GameScreen::Level));
        EXPECT_TRUE(flow.IsLeaving());

        // Still the menu while it fades out.
        flow.Update(ScreenFadeOutDuration * 0.9f);
        EXPECT_EQ(flow.GetScreen(), GameScreen::MainMenu);
        EXPECT_EQ(flow.TakeBegunScreen(), std::nullopt);

        flow.Update(ScreenFadeOutDuration * 0.2f);
        EXPECT_EQ(flow.GetScreen(), GameScreen::Level);
        EXPECT_EQ(flow.TakeBegunScreen(), GameScreen::Level);
        EXPECT_FLOAT_EQ(flow.GetDarkness(), 1.0f);
        EXPECT_FALSE(flow.IsLeaving());
    }

    TEST(ScreenFlow, TheTimeShownCountsFromTheEndOfTheFadeIn)
    {
        ScreenFlow flow(GameScreen::Splash);
        flow.Update(ScreenFadeInDuration * 0.5f);
        EXPECT_FLOAT_EQ(flow.GetTimeShown(), 0.0f);

        flow.Update(ScreenFadeInDuration);
        flow.Update(1.5f);
        EXPECT_FLOAT_EQ(flow.GetTimeShown(), 1.5f);

        flow.GoTo(GameScreen::MainMenu);
        EXPECT_FLOAT_EQ(flow.GetTimeShown(), 0.0f);
    }

    TEST(ScreenFlow, ASecondChoiceWhileLeavingIsIgnored)
    {
        ScreenFlow flow(GameScreen::MainMenu);
        flow.Update(ScreenFadeInDuration);
        ASSERT_TRUE(flow.GoTo(GameScreen::Level));

        EXPECT_FALSE(flow.GoTo(GameScreen::MainMenu));

        flow.Update(ScreenFadeOutDuration);
        EXPECT_EQ(flow.GetScreen(), GameScreen::Level);
    }

    TEST(ScreenFlow, LeavingDuringTheFadeInStartsFromTheDarknessReached)
    {
        ScreenFlow flow(GameScreen::MainMenu);
        flow.Update(ScreenFadeInDuration * 0.25f);
        const float darkness = flow.GetDarkness();

        ASSERT_TRUE(flow.GoTo(GameScreen::Level));

        EXPECT_NEAR(flow.GetDarkness(), darkness, 1e-5f);
    }
}
