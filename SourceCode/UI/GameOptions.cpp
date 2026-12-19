#include "UI/GameOptions.h"

#include "Core/Files/SettingsFile.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace Abomination::UI
{
    namespace
    {
        // In the order of the values of the enums (see Core::SettingsFile::Bind).
        constexpr std::array<std::string_view, 3> ScreenModeNames = {"windowed", "borderless", "fullscreen"};
        constexpr std::array<std::string_view, 3> VSyncModeNames = {"off", "on", "adaptive"};
    }

    void BindGameOptions(Core::SettingsFile& file, GameOptions& options)
    {
        DisplayOptions& display = options.display;
        file.Bind("display.window_mode", display.windowMode, ScreenModeNames);
        file.Bind("display.width", display.resolution.width);
        file.Bind("display.height", display.resolution.height);
        file.Bind("display.vsync", display.vSync, VSyncModeNames);
        file.Bind("display.fps_limit", display.fpsLimit);
        file.Bind("display.show_fps", display.isFPSShown);
        file.Bind("display.brightness", display.brightness);
    }

    float GetBrightnessStops(int brightness)
    {
        // A step is a fifth of a stop either way from the middle.
        const int step = std::clamp(brightness, 0, OptionStepCount);
        return static_cast<float>(step - OptionStepCount / 2) / static_cast<float>(OptionStepCount / 2);
    }

}
