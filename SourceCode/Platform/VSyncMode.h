#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <utility>

namespace Abomination::Platform
{
    // How SwapBuffers() waits for the monitor refresh.
    enum class VSyncMode : std::uint8_t
    {
        // No waiting: the frame is shown at once, even in the middle of a refresh. The frame rate is as high as the
        // computer allows, and a fast turn may show a tear: the upper part of the screen from one frame, the lower
        // part from the next.
        Off,

        // Every frame waits for the next refresh: no tearing, and the frame rate never exceeds the refresh rate. A frame
        // that misses a refresh waits for the one after it, so 59 FPS on a 60 Hz monitor drops to 30.
        On,

        // Like On while the game keeps up with the refresh rate; a late frame is shown at once instead of waiting a
        // whole refresh more: a short tear instead of a drop to half the frame rate. Not every driver supports it;
        // then the window falls back to On.
        Adaptive,
    };

    // Names for the debug overlay and the log, in the order of the enum values.
    inline constexpr std::array<std::string_view, 3> VSyncModeNames = {"Off", "On", "Adaptive"};

    [[nodiscard]] constexpr std::string_view GetVSyncModeName(VSyncMode mode) noexcept
    {
        return VSyncModeNames[std::to_underlying(mode)];
    }

    // The swap interval of the mode (see SDL_GL_SetSwapInterval): how many monitor refreshes SwapBuffers() waits for,
    // 0 none, 1 one; -1 is one, but not for a frame that is already late (adaptive V-Sync).
    [[nodiscard]] constexpr int GetSwapInterval(VSyncMode mode) noexcept
    {
        switch (mode)
        {
        case VSyncMode::Off:
            return 0;
        case VSyncMode::On:
            return 1;
        case VSyncMode::Adaptive:
            return -1;
        }

        return 0;
    }
}
