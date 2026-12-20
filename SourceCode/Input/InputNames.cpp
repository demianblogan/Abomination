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
            {"Weapon wheel (hold)", "Weapons"},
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
                else
                    return std::string(GetMouseButtonName(input));
            },
            binding);
    }
}
