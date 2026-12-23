#include "Input/InputDevices.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace Abomination::Input
{
    void UpdateDeviceInUse(InputDevices& devices) noexcept
    {
        // Pixels of movement in one frame.
        constexpr float SmallestMouseMovement = 3.0f;

        const Mouse& mouse = devices.mouse;
        const Gamepad& gamepad = devices.gamepad;
        const bool isGamepadTouched = gamepad.WasAnyButtonPressed() || gamepad.GetLeftStick() != glm::vec2(0.0f) ||
                                      gamepad.GetRightStick() != glm::vec2(0.0f);
        const bool isKeyboardOrMouseTouched = devices.keyboard.WasAnyKeyPressed() || mouse.WasAnyButtonPressed() ||
                                              mouse.GetWheelMovement() != 0.0f ||
                                              glm::length(mouse.GetMovement()) >= SmallestMouseMovement;
        if (isGamepadTouched)
            devices.deviceInUse = DeviceInUse::Gamepad;
        else if (isKeyboardOrMouseTouched)
            devices.deviceInUse = DeviceInUse::KeyboardAndMouse;
    }

    bool WasAnyInputPressed(const InputDevices& devices) noexcept
    {
        return devices.keyboard.WasAnyKeyPressed() || devices.mouse.WasAnyButtonPressed() ||
               devices.gamepad.WasAnyButtonPressed();
    }
}
