#pragma once

#include "Platform/WindowSizing.h"
#include "UI/GameOptions.h"

#include <string>
#include <string_view>

namespace Abomination::UI
{
    // How a row of an options page shows its value: a carousel, ◄ VALUE ►, with a word, or with a bar of diamonds
    // (OptionStepCount of them, so many filled). An arrow is dim where the value can go no further.
    struct OptionRowView
    {
        // The word of a carousel; on a slider (isBar), the number beside it.
        std::string text;
        bool isBar = false;
        int filledSteps = 0;
        bool canDecrease = false;
        bool canIncrease = false;
        // Shown, but grey and not to be changed now (the FPS limit with V-Sync on); its hint says why.
        bool isDisabled = false;
    };

    // What the letter beside the selected row says of it: its name, and a sentence or two.
    struct OptionHint
    {
        std::string_view title;
        std::string_view text;
    };

    // The rows of the Display page, from the top: WINDOW MODE, RESOLUTION, V-SYNC, FPS LIMIT, SHOW FPS and BRIGHTNESS.
    // Kept apart from RmlUi, so they can be tested: the menu (see MainMenu) shows what these say.
    inline constexpr int DisplayRowCount = 6;

    // The row as it shows the options. In borderless the resolution is the desktop's and cannot be changed.
    [[nodiscard]] OptionRowView DescribeDisplayRow(int row, const DisplayOptions& options,
                                                   const Platform::DisplayResolutions& resolutions);

    // Moves the value of a row a step (-1 back, 1 on). wraps: past the last value to the first and back (Enter and a
    // click on the name), or not (the arrows). A new window mode takes the resolution that goes with it: the desktop in
    // fullscreen, the usual size of a window in windowed. Returns whether the options changed.
    bool ChangeDisplayRow(int row, int step, bool wraps, DisplayOptions& options,
                          const Platform::DisplayResolutions& resolutions);

    // Sets a row shown as a bar to so many steps (a click on a diamond). Returns whether the options changed.
    bool SetDisplayRowSteps(int row, int steps, DisplayOptions& options);

    // Whether two sets of options look the same on the screen: the resolution in use counts, not the one remembered (a
    // borderless window has the desktop's whatever it remembers). SAVE lights up only when they do not.
    // Whether the FPS limit counts: only with V-Sync off (with it, the monitor sets the pace).
    [[nodiscard]] bool IsFPSLimitUsed(const DisplayOptions& options);

    [[nodiscard]] bool AreSameOnScreen(const DisplayOptions& first, const DisplayOptions& second,
                                       const Platform::DisplayResolutions& resolutions);

    [[nodiscard]] OptionHint GetDisplayRowHint(int row);

    // The resolution a window mode starts with (see ChangeDisplayRow), and the one in use for any mode: the options' own,
    // or that one while they have none (0 x 0).
    [[nodiscard]] Platform::WindowSize GetDefaultResolution(Platform::ScreenMode mode,
                                                            const Platform::DisplayResolutions& resolutions);
    [[nodiscard]] Platform::WindowSize GetResolutionInUse(const DisplayOptions& options,
                                                          const Platform::DisplayResolutions& resolutions);
}
