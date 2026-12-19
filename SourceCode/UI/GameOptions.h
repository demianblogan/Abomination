#pragma once

#include "Platform/ScreenMode.h"
#include "Platform/VSyncMode.h"
#include "Platform/WindowSizing.h"

namespace Abomination::Core
{
    class SettingsFile;
}

namespace Abomination::UI
{
    // The number of steps of a setting shown as a bar of diamonds (brightness): 0..10, the middle (5) the usual value.
    inline constexpr int OptionStepCount = 10;

    // The options of the Display page (see DisplayOptionRows).
    struct DisplayOptions
    {
        Platform::ScreenMode windowMode = Platform::ScreenMode::Borderless;

        // In pixels: the size of the window (windowed) or the mode of the monitor (fullscreen); borderless always uses
        // the desktop. 0 x 0 until the game has chosen one (the desktop, or the size of a window by default).
        Platform::WindowSize resolution;

        Platform::VSyncMode vSync = Platform::VSyncMode::On;

        // Frames a second at most; 0 for no limit.
        int fpsLimit = 0;

        bool isFPSShown = false;

        // Steps of OptionStepCount (see GetBrightnessStops).
        int brightness = OptionStepCount / 2;
    };

    // Everything the player sets in the options menu, kept in Options.settings in their own folder (see
    // Platform::GetUserDataDirectory). The pages of the other sections come in their own steps.
    struct GameOptions
    {
        DisplayOptions display;
    };

    // Binds every option to its name in the file ("display.window_mode = borderless").
    void BindGameOptions(Core::SettingsFile& file, GameOptions& options);

    // Brightness: how many stops the exposure moves, from -1 (step 0: half as bright) through 0 (the middle) to +1 (step
    // 10: twice as bright).
    [[nodiscard]] float GetBrightnessStops(int brightness);

}
