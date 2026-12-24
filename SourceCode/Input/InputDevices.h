#pragma once

#include "Input/Gamepad.h"
#include "Input/Keyboard.h"
#include "Input/Mouse.h"

#include <cstdint>

namespace Abomination::Input
{
    // What the player plays with now.
    enum class DeviceInUse : std::uint8_t
    {
        KeyboardAndMouse,
        Gamepad,
    };

    // The state of all input devices for the current frame. The platform layer fills it once per frame,
    // the game reads it.
    struct InputDevices
    {
        Keyboard keyboard;
        Mouse mouse;
        Gamepad gamepad;

        // The one touched last (see UpdateDeviceInUse).
        DeviceInUse deviceInUse = DeviceInUse::KeyboardAndMouse;

        // The window stopped receiving input during this frame (Alt+Tab, a click on another window): the game pauses.
        bool hasLostFocus = false;

        // The gamepad the player was playing with got disconnected during this frame (its battery died): the game pauses.
        bool hasLostGamepad = false;
    };

    // Finds what the player plays with from the input of this frame: whatever was touched. With nothing touched it stays as
    // it was; a mouse nudged by the table does not count.
    void UpdateDeviceInUse(InputDevices& devices) noexcept;

    // Some key or button of any device went down in this frame (the splash and GAME OVER wait for one).
    [[nodiscard]] bool WasAnyInputPressed(const InputDevices& devices) noexcept;
}
