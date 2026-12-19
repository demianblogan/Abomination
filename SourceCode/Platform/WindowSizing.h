#pragma once

#include <vector>

namespace Abomination::Platform
{
    struct WindowSize
    {
        int width = 0;
        int height = 0;

        friend bool operator==(const WindowSize&, const WindowSize&) = default;
    };

    // The sizes the options offer, in pixels, from the smallest: the modes of the monitor for exclusive fullscreen, and
    // the sizes a window can have (those smaller than the desktop, and the size the window gets by default). The desktop
    // is what borderless always uses.
    struct DisplayResolutions
    {
        std::vector<WindowSize> fullscreen;
        std::vector<WindowSize> windowed;
        WindowSize desktop;
        WindowSize defaultWindowed;
    };

    // Part of the usable area of the monitor a window in windowed mode takes: big enough to play in, small enough to
    // leave room around it (the title bar, other programs next to the game).
    inline constexpr float WindowedScreenFraction = 0.75f;

    // The shape of the window in windowed mode: 16:9, the shape of almost every monitor today.
    inline constexpr float WindowedAspectRatio = 16.0f / 9.0f;

    // The size of the window in windowed mode on a monitor whose usable area (the screen without the taskbar) is
    // usableArea: the largest 16:9 rectangle that fits into WindowedScreenFraction of it in both directions.
    // Works in any units (pixels or screen coordinates), the result is in the units of usableArea.
    // Returns {0, 0} if the usable area is empty.
    //
    // No SDL here: the calculation is separate from Window so it can be tested without a monitor.
    [[nodiscard]] WindowSize CalculateWindowedSize(WindowSize usableArea);
}
