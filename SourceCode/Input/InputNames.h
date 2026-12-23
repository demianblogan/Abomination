#pragma once

#include "Input/Action.h"
#include "Input/InputBindings.h"

#include <string>
#include <string_view>

namespace Abomination::Input
{
    // Names of the controls for people: the Controls window of the debug overlay, and later the options menu (0.8).

    // What an action does and the group it is shown in: {"Move forward", "Movement"}.
    struct ActionDescription
    {
        std::string_view name;
        std::string_view group;
    };

    [[nodiscard]] ActionDescription DescribeAction(Action action);

    // The name of a key as it is printed on a US keyboard: "W", "Space", "Left Alt", "`".
    [[nodiscard]] std::string_view GetKeyName(Key key);

    // "Left mouse button", "Mouse button 4" (the back side button), ...
    [[nodiscard]] std::string_view GetMouseButtonName(MouseButton button);

    // The name of a button of a gamepad as an Xbox controller calls it: "Gamepad A", "Gamepad LB".
    [[nodiscard]] std::string_view GetGamepadButtonName(GamepadButton button);

    // "Left stick up", ...
    [[nodiscard]] std::string_view GetStickDirectionName(StickDirection direction);

    // A binding as text: "W", "Left Alt + Enter", "Right mouse button".
    [[nodiscard]] std::string FormatBinding(const InputBinding& binding);
}
