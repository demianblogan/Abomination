#include "UI/DisplayOptionRows.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <format>
#include <limits>
#include <utility>
#include <vector>

namespace Abomination::UI
{
    namespace
    {
        enum Row
        {
            WindowModeRow,
            ResolutionRow,
            VSyncRow,
            FPSLimitRow,
            ShowFPSRow,
            BrightnessRow,
        };

        // In the order of the values of Platform::ScreenMode and VSyncMode.
        constexpr std::array<std::string_view, 3> WindowModeTexts = {"WINDOWED", "BORDERLESS", "FULLSCREEN"};
        constexpr std::array<std::string_view, 3> VSyncTexts = {"OFF", "ON", "ADAPTIVE"};

        // The limits offered, 0 for none; the refresh rates of usual monitors and half of 60.
        constexpr std::array<int, 7> FPSLimits = {0, 30, 60, 120, 144, 165, 240};

        constexpr std::array<OptionHint, DisplayRowCount> Hints = {{
            {"WINDOW MODE", "Windowed: the game in a window you can move. Borderless: a window as large as the screen, "
                            "quick to leave with Alt+Tab. Fullscreen: the screen is the game's alone, sometimes a little "
                            "faster."},
            {"RESOLUTION", "How many pixels the picture has. More is sharper, fewer is faster. In borderless the game "
                           "uses the resolution of the desktop."},
            {"V-SYNC", "Waits for the monitor before showing a frame, so the picture does not tear in two. Adaptive "
                       "waits only while the game keeps up with the monitor."},
            {"FPS LIMIT", "The most frames a second the game draws. A limit keeps a computer cooler and quieter. Only "
                          "with V-Sync off: with it on, the monitor sets the pace."},
            {"SHOW FPS", "A small counter in the corner of the screen: how many frames a second the game draws."},
            {"BRIGHTNESS", "How bright the whole picture is. The night should stay dark: turn it up only until you can "
                           "make out the shapes in the shadows."},
        }};

        // A value moved a step among count values: wrapping round, or stopping at the ends.
        int Step(int value, int step, int count, bool wraps)
        {
            if (wraps)
                return ((value + step) % count + count) % count;
            return std::clamp(value + step, 0, count - 1);
        }

        // The resolutions offered for a window mode (none in borderless).
        const std::vector<Platform::WindowSize>& GetChoices(Platform::ScreenMode mode,
                                                            const Platform::DisplayResolutions& resolutions)
        {
            static const std::vector<Platform::WindowSize> none;
            if (mode == Platform::ScreenMode::Fullscreen)
                return resolutions.fullscreen;
            if (mode == Platform::ScreenMode::Windowed)
                return resolutions.windowed;
            return none;
        }

        // The place of a resolution among the choices, or of the closest one by the number of pixels (a size saved on
        // another monitor).
        int FindResolution(const std::vector<Platform::WindowSize>& choices, Platform::WindowSize resolution)
        {
            int best = 0;
            long long bestDifference = std::numeric_limits<long long>::max();
            const long long area = static_cast<long long>(resolution.width) * resolution.height;
            for (std::size_t index = 0; index < choices.size(); ++index)
            {
                const long long difference =
                    std::llabs(static_cast<long long>(choices[index].width) * choices[index].height - area);
                if (difference < bestDifference)
                {
                    best = static_cast<int>(index);
                    bestDifference = difference;
                }
            }
            return best;
        }

        int FindFPSLimit(int limit)
        {
            const auto found = std::ranges::find(FPSLimits, limit);
            return found == FPSLimits.end() ? 0 : static_cast<int>(found - FPSLimits.begin());
        }

        OptionRowView Carousel(std::string text, int index, int count)
        {
            return {.text = std::move(text), .canDecrease = index > 0, .canIncrease = index < count - 1};
        }

        OptionRowView Bar(int steps)
        {
            // 0 to 10 steps shown as 0% to 100%.
            return {.text = std::format("{}%", steps * 10), .isBar = true, .filledSteps = steps, .canDecrease = steps > 0,
                    .canIncrease = steps < OptionStepCount};
        }
    }

    OptionRowView DescribeDisplayRow(int row, const DisplayOptions& options, const Platform::DisplayResolutions& resolutions)
    {
        switch (row)
        {
            case WindowModeRow:
            {
                const auto index = static_cast<int>(options.windowMode);
                return Carousel(std::string(WindowModeTexts[static_cast<std::size_t>(index)]), index, 3);
            }
            case ResolutionRow:
            {
                const Platform::WindowSize size = GetResolutionInUse(options, resolutions);
                const std::string text = std::format("{} × {}", size.width, size.height);
                const std::vector<Platform::WindowSize>& choices = GetChoices(options.windowMode, resolutions);
                if (choices.empty())
                    return {.text = text};
                return Carousel(text, FindResolution(choices, size), static_cast<int>(choices.size()));
            }
            case VSyncRow:
            {
                const auto index = static_cast<int>(options.vSync);
                return Carousel(std::string(VSyncTexts[static_cast<std::size_t>(index)]), index, 3);
            }
            case FPSLimitRow:
            {
                // With V-Sync the monitor sets the pace: the limit is kept for later, but grey and still.
                const std::string text = options.fpsLimit > 0 ? std::to_string(options.fpsLimit) : "OFF";
                if (!IsFPSLimitUsed(options))
                    return {.text = text, .isDisabled = true};
                return Carousel(text, FindFPSLimit(options.fpsLimit), static_cast<int>(FPSLimits.size()));
            }
            case ShowFPSRow:
                return Carousel(options.isFPSShown ? "ON" : "OFF", options.isFPSShown ? 1 : 0, 2);
            case BrightnessRow:
                return Bar(options.brightness);
            default:
                return {};
        }
    }

    bool ChangeDisplayRow(int row, int step, bool wraps, DisplayOptions& options,
                          const Platform::DisplayResolutions& resolutions)
    {
        const DisplayOptions old = options;
        switch (row)
        {
            case WindowModeRow:
                options.windowMode =
                    static_cast<Platform::ScreenMode>(Step(static_cast<int>(options.windowMode), step, 3, wraps));
                if (options.windowMode != old.windowMode)
                    options.resolution = GetDefaultResolution(options.windowMode, resolutions);
                break;
            case ResolutionRow:
            {
                const std::vector<Platform::WindowSize>& choices = GetChoices(options.windowMode, resolutions);
                if (choices.empty())
                    break;
                const int index = FindResolution(choices, GetResolutionInUse(options, resolutions));
                options.resolution =
                    choices[static_cast<std::size_t>(Step(index, step, static_cast<int>(choices.size()), wraps))];
                break;
            }
            case VSyncRow:
                options.vSync = static_cast<Platform::VSyncMode>(Step(static_cast<int>(options.vSync), step, 3, wraps));
                break;
            case FPSLimitRow:
                if (!IsFPSLimitUsed(options))
                    break;
                options.fpsLimit = FPSLimits[static_cast<std::size_t>(
                    Step(FindFPSLimit(options.fpsLimit), step, static_cast<int>(FPSLimits.size()), wraps))];
                break;
            case ShowFPSRow:
                options.isFPSShown = Step(options.isFPSShown ? 1 : 0, step, 2, wraps) == 1;
                break;
            case BrightnessRow:
                options.brightness = Step(options.brightness, step, OptionStepCount + 1, false);
                break;
            default:
                break;
        }
        return !AreSameOnScreen(options, old, resolutions);
    }

    bool SetDisplayRowSteps(int row, int steps, DisplayOptions& options)
    {
        if (row != BrightnessRow)
            return false;
        const int clamped = std::clamp(steps, 0, OptionStepCount);
        return std::exchange(options.brightness, clamped) != clamped;
    }

    bool IsFPSLimitUsed(const DisplayOptions& options)
    {
        return options.vSync == Platform::VSyncMode::Off;
    }

    bool AreSameOnScreen(const DisplayOptions& first, const DisplayOptions& second,
                         const Platform::DisplayResolutions& resolutions)
    {
        return first.windowMode == second.windowMode &&
               GetResolutionInUse(first, resolutions) == GetResolutionInUse(second, resolutions) &&
               first.vSync == second.vSync && first.fpsLimit == second.fpsLimit && first.isFPSShown == second.isFPSShown &&
               first.brightness == second.brightness;
    }

    OptionHint GetDisplayRowHint(int row)
    {
        return row >= 0 && row < DisplayRowCount ? Hints[static_cast<std::size_t>(row)] : OptionHint{};
    }

    Platform::WindowSize GetDefaultResolution(Platform::ScreenMode mode, const Platform::DisplayResolutions& resolutions)
    {
        return mode == Platform::ScreenMode::Windowed ? resolutions.defaultWindowed : resolutions.desktop;
    }

    Platform::WindowSize GetResolutionInUse(const DisplayOptions& options, const Platform::DisplayResolutions& resolutions)
    {
        if (options.windowMode == Platform::ScreenMode::Borderless)
            return resolutions.desktop;
        if (options.resolution.width > 0 && options.resolution.height > 0)
            return options.resolution;
        return GetDefaultResolution(options.windowMode, resolutions);
    }
}
