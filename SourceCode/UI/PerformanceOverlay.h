#pragma once

#include <array>
#include <string>
#include <string_view>

namespace Abomination::Core
{
    class FrameLimiter;
    class FrameStatistics;
}

namespace Abomination::Platform
{
    class Window;
}

namespace Abomination::UI
{
    // What Display > Show performance shows in the top-left corner of the game window. Both stay on the screen after the
    // debug overlay is hidden, and neither takes the mouse: the game is played as usual under them.
    enum class PerformanceDisplay
    {
        Off,
        // Only the frames per second, in a small box.
        FPSCounter,
        // The version, the GPU, FPS, the frame time, V-Sync, the FPS limit and the graph of the frame times.
        Panel
    };

    // The items of Display > Show performance, in the order of PerformanceDisplay.
    inline constexpr std::array<std::string_view, 3> PerformanceDisplayNames = {"Off", "FPS in corner", "Panel"};

    // Draws the FPS counter or the panel, or nothing when display is Off. isMenuBarVisible puts them below the menu bar
    // of the debug overlay while it is shown.
    void DrawPerformanceOverlay(PerformanceDisplay display, bool isMenuBarVisible,
                                const Core::FrameStatistics& frameStatistics, const Platform::Window& window,
                                const Core::FrameLimiter& frameLimiter, std::string_view GPUName);

    // "Unlimited" or "144 FPS": the text of a frame rate limit, in the panel and in the Display menu.
    [[nodiscard]] std::string FormatFPSLimit(int maxFPS);
}
