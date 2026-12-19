#include "UI/DisplayOptionRows.h"

#include <gtest/gtest.h>

namespace Abomination::UI
{
    namespace
    {
        // The rows of the Display page, from the top (see DisplayOptionRows.h).
        constexpr int WindowModeRow = 0;
        constexpr int ResolutionRow = 1;
        constexpr int VSyncRow = 2;
        constexpr int FPSLimitRow = 3;
        constexpr int BrightnessRow = 5;

        // A monitor of 1920 x 1080 with two smaller modes; a window may be at most 1600 x 900.
        Platform::DisplayResolutions MakeResolutions()
        {
            return {.fullscreen = {{1280, 720}, {1600, 900}, {1920, 1080}},
                    .windowed = {{1280, 720}, {1600, 900}},
                    .desktop = {1920, 1080},
                    .defaultWindowed = {1600, 900}};
        }
    }

    TEST(DisplayOptionRows, BorderlessShowsTheDesktopAndCannotChangeIt)
    {
        DisplayOptions options;
        const Platform::DisplayResolutions resolutions = MakeResolutions();

        const OptionRowView view = DescribeDisplayRow(ResolutionRow, options, resolutions);

        EXPECT_EQ(view.text, "1920 × 1080");
        EXPECT_FALSE(view.canDecrease);
        EXPECT_FALSE(view.canIncrease);
        EXPECT_FALSE(ChangeDisplayRow(ResolutionRow, 1, true, options, resolutions));
    }

    TEST(DisplayOptionRows, AWindowStartsAtItsUsualSize)
    {
        DisplayOptions options;
        const Platform::DisplayResolutions resolutions = MakeResolutions();

        EXPECT_TRUE(ChangeDisplayRow(WindowModeRow, -1, false, options, resolutions));

        EXPECT_EQ(options.windowMode, Platform::ScreenMode::Windowed);
        EXPECT_EQ(options.resolution, (Platform::WindowSize{1600, 900}));
    }

    TEST(DisplayOptionRows, ArrowsStopAtTheEndsAndEnterWrapsRound)
    {
        DisplayOptions options;
        options.windowMode = Platform::ScreenMode::Fullscreen;
        options.resolution = {1920, 1080};
        const Platform::DisplayResolutions resolutions = MakeResolutions();

        EXPECT_FALSE(ChangeDisplayRow(ResolutionRow, 1, false, options, resolutions));
        EXPECT_TRUE(ChangeDisplayRow(ResolutionRow, 1, true, options, resolutions));

        EXPECT_EQ(options.resolution, (Platform::WindowSize{1280, 720}));
    }

    TEST(DisplayOptionRows, ASizeFromAnotherMonitorGoesToTheClosestOne)
    {
        DisplayOptions options;
        options.windowMode = Platform::ScreenMode::Fullscreen;
        options.resolution = {2560, 1440};
        const Platform::DisplayResolutions resolutions = MakeResolutions();

        EXPECT_TRUE(ChangeDisplayRow(ResolutionRow, -1, false, options, resolutions));

        EXPECT_EQ(options.resolution, (Platform::WindowSize{1600, 900}));
    }

    TEST(DisplayOptionRows, TheFPSLimitIsGreyWithVSync)
    {
        DisplayOptions options;
        const Platform::DisplayResolutions resolutions = MakeResolutions();

        EXPECT_TRUE(DescribeDisplayRow(FPSLimitRow, options, resolutions).isDisabled);
        EXPECT_FALSE(ChangeDisplayRow(FPSLimitRow, 1, false, options, resolutions));
        EXPECT_FALSE(IsFPSLimitUsed(options));
    }

    TEST(DisplayOptionRows, TheFPSLimitGoesThroughItsValues)
    {
        DisplayOptions options;
        options.vSync = Platform::VSyncMode::Off;
        const Platform::DisplayResolutions resolutions = MakeResolutions();

        EXPECT_EQ(DescribeDisplayRow(FPSLimitRow, options, resolutions).text, "OFF");
        EXPECT_TRUE(ChangeDisplayRow(FPSLimitRow, 1, false, options, resolutions));
        EXPECT_EQ(options.fpsLimit, 30);
        EXPECT_TRUE(ChangeDisplayRow(FPSLimitRow, -1, true, options, resolutions));
        EXPECT_TRUE(ChangeDisplayRow(FPSLimitRow, -1, true, options, resolutions));

        EXPECT_EQ(options.fpsLimit, 240);
    }

    TEST(DisplayOptionRows, ABarShowsItsStepsAndAClickSetsThem)
    {
        DisplayOptions options;
        const Platform::DisplayResolutions resolutions = MakeResolutions();

        EXPECT_TRUE(SetDisplayRowSteps(BrightnessRow, 8, options));
        const OptionRowView view = DescribeDisplayRow(BrightnessRow, options, resolutions);

        EXPECT_TRUE(view.isBar);
        EXPECT_EQ(view.filledSteps, 8);
        EXPECT_EQ(view.text, "80%");
        EXPECT_FALSE(SetDisplayRowSteps(BrightnessRow, 8, options));
        EXPECT_FALSE(SetDisplayRowSteps(VSyncRow, 2, options));
    }

    TEST(DisplayOptionRows, ARememberedSizeDoesNotCountInBorderless)
    {
        DisplayOptions remembered;
        remembered.resolution = {1280, 720};
        const Platform::DisplayResolutions resolutions = MakeResolutions();

        EXPECT_TRUE(AreSameOnScreen(remembered, DisplayOptions{}, resolutions));
        remembered.windowMode = Platform::ScreenMode::Fullscreen;
        EXPECT_FALSE(AreSameOnScreen(remembered, DisplayOptions{}, resolutions));
    }

    TEST(DisplayOptionRows, EveryRowHasAHint)
    {
        for (int row = 0; row < DisplayRowCount; ++row)
        {
            EXPECT_FALSE(GetDisplayRowHint(row).title.empty());
            EXPECT_FALSE(GetDisplayRowHint(row).text.empty());
        }
        EXPECT_TRUE(GetDisplayRowHint(DisplayRowCount).title.empty());
    }
}
