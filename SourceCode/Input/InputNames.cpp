#include "Input/InputNames.h"

#include <array>
#include <format>
#include <type_traits>
#include <utility>
#include <variant>

namespace Abomination::Input
{
    namespace
    {
        // In the order of Action; the static_assert below fails when an action is added without a description.
        constexpr std::array<ActionDescription, ActionCount> ActionDescriptions = {{
            {"Move forward", "Movement"},
            {"Move back", "Movement"},
            {"Move left", "Movement"},
            {"Move right", "Movement"},
            {"Fly up (free camera)", "Movement"},
            {"Fly down (free camera)", "Movement"},
            {"Fly faster (free camera)", "Movement"},
            {"Look around with the overlay open", "Movement"},
            {"Fire", "Player"},
            {"Jump", "Player"},
            {"Flashlight on / off", "Player"},
            {"Axe", "Weapons"},
            {"Shotgun", "Weapons"},
            {"Next weapon", "Weapons"},
            {"Weapon wheel (hold)", "Weapons"},
            {"Letters", "Player"},
            {"Pause, back in a menu", "Game"},
            {"Windowed / borderless", "Game"},
            {"Debug overlay", "Developer tools"},
            {"Console", "Developer tools"},
            {"Free camera (flies through walls)", "Developer tools"},
            {"Copy the place (--start)", "Developer tools"},
        }};
        static_assert(ActionDescriptions.size() == ActionCount);
    }

    ActionDescription DescribeAction(Action action)
    {
        return ActionDescriptions[std::to_underlying(action)];
    }

    std::string_view GetKeyName(Key key)
    {
        switch (key)
        {
        case Key::A:
            return "A";
        case Key::D:
            return "D";
        case Key::E:
            return "E";
        case Key::F:
            return "F";
        case Key::L:
            return "L";
        case Key::Q:
            return "Q";
        case Key::S:
            return "S";
        case Key::W:
            return "W";
        case Key::Digit1:
            return "1";
        case Key::Digit2:
            return "2";
        case Key::Enter:
            return "Enter";
        case Key::Escape:
            return "Escape";
        case Key::Space:
            return "Space";
        case Key::Grave:
            return "`";
        case Key::F1:
            return "F1";
        case Key::F2:
            return "F2";
        case Key::F3:
            return "F3";
        case Key::LeftShift:
            return "Left Shift";
        case Key::LeftAlt:
            return "Left Alt";
        case Key::RightAlt:
            return "Right Alt";
        }

        // A key added to Key but not here yet.
        return "?";
    }

    std::string_view GetMouseButtonName(MouseButton button)
    {
        switch (button)
        {
        case MouseButton::Left:
            return "Left mouse button";
        case MouseButton::Middle:
            return "Middle mouse button";
        case MouseButton::Right:
            return "Right mouse button";
        case MouseButton::Back:
            return "Mouse button 4";
        case MouseButton::Forward:
            return "Mouse button 5";
        }
        return "?";
    }

    std::string_view GetGamepadButtonName(GamepadButton button)
    {
        switch (button)
        {
        case GamepadButton::South:
            return "Gamepad A";
        case GamepadButton::East:
            return "Gamepad B";
        case GamepadButton::West:
            return "Gamepad X";
        case GamepadButton::North:
            return "Gamepad Y";
        case GamepadButton::Back:
            return "Gamepad View";
        case GamepadButton::Guide:
            return "Gamepad Guide";
        case GamepadButton::Start:
            return "Gamepad Menu";
        case GamepadButton::LeftStick:
            return "Left stick pressed";
        case GamepadButton::RightStick:
            return "Right stick pressed";
        case GamepadButton::LeftShoulder:
            return "Gamepad LB";
        case GamepadButton::RightShoulder:
            return "Gamepad RB";
        case GamepadButton::DPadUp:
            return "D-pad up";
        case GamepadButton::DPadDown:
            return "D-pad down";
        case GamepadButton::DPadLeft:
            return "D-pad left";
        case GamepadButton::DPadRight:
            return "D-pad right";
        case GamepadButton::LeftTrigger:
            return "Gamepad LT";
        case GamepadButton::RightTrigger:
            return "Gamepad RT";
        }
        return "?";
    }

    std::string_view GetStickDirectionName(StickDirection direction)
    {
        switch (direction)
        {
        case StickDirection::LeftStickUp:
            return "Left stick up";
        case StickDirection::LeftStickDown:
            return "Left stick down";
        case StickDirection::LeftStickLeft:
            return "Left stick left";
        case StickDirection::LeftStickRight:
            return "Left stick right";
        }
        return "?";
    }

    std::string FormatBinding(const InputBinding& binding)
    {
        // std::visit calls the lambda with whatever the variant holds; "if constexpr" picks the branch for its type
        // while compiling, so each branch may use what only that type has.
        return std::visit(
            [](const auto& input) -> std::string
            {
                using Input = std::decay_t<decltype(input)>;
                if constexpr (std::is_same_v<Input, Key>)
                    return std::string(GetKeyName(input));
                else if constexpr (std::is_same_v<Input, KeyCombination>)
                    return std::format("{} + {}", GetKeyName(input.modifier), GetKeyName(input.key));
                else if constexpr (std::is_same_v<Input, MouseButton>)
                    return std::string(GetMouseButtonName(input));
                else if constexpr (std::is_same_v<Input, GamepadButton>)
                    return std::string(GetGamepadButtonName(input));
                else
                    return std::string(GetStickDirectionName(input));
            },
            binding);
    }
}
