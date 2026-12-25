#include "Input/InputBindings.h"

#include <utility>

namespace Abomination::Input
{
    InputBindings InputBindings::CreateDefault()
    {
        InputBindings bindings;

        bindings.Bind(Action::MoveForward, Key::W);
        bindings.Bind(Action::MoveBackward, Key::S);
        bindings.Bind(Action::MoveLeft, Key::A);
        bindings.Bind(Action::MoveRight, Key::D);
        bindings.Bind(Action::MoveDown, Key::Q);
        bindings.Bind(Action::MoveUp, Key::E);
        bindings.Bind(Action::MoveFaster, Key::LeftShift);
        bindings.Bind(Action::LookAroundMode, MouseButton::Right);
        bindings.Bind(Action::Jump, Key::Space);
        bindings.Bind(Action::Fire, MouseButton::Left);
        bindings.Bind(Action::ToggleFlashlight, Key::F);
        bindings.Bind(Action::SelectWeapon1, Key::Digit1);
        bindings.Bind(Action::SelectWeapon2, Key::Digit2);
        // Q also moves the free-fly camera down: the player does not use MoveDown, the free-fly camera has no weapons.
        bindings.Bind(Action::OpenWeaponWheel, Key::Q);
        bindings.Bind(Action::OpenLetters, Key::L);
        bindings.Bind(Action::Pause, Key::Escape);
        bindings.Bind(Action::ToggleScreenMode, KeyCombination{.modifier = Key::LeftAlt, .key = Key::Enter});
        bindings.Bind(Action::ToggleScreenMode, KeyCombination{.modifier = Key::RightAlt, .key = Key::Enter});
        bindings.Bind(Action::ToggleDebugOverlay, Key::F1);
        bindings.Bind(Action::ToggleConsole, Key::Grave);
        bindings.Bind(Action::ToggleFreeFlyCamera, Key::F2);
        bindings.Bind(Action::CopyPlace, Key::F3);

        // The gamepad. The right stick turns the view and is no action: it is an amount, like the movement of the mouse.
        bindings.Bind(Action::MoveForward, StickDirection::LeftStickUp);
        bindings.Bind(Action::MoveBackward, StickDirection::LeftStickDown);
        bindings.Bind(Action::MoveLeft, StickDirection::LeftStickLeft);
        bindings.Bind(Action::MoveRight, StickDirection::LeftStickRight);
        bindings.Bind(Action::Jump, GamepadButton::South);
        bindings.Bind(Action::Fire, GamepadButton::RightTrigger);
        bindings.Bind(Action::SelectNextWeapon, GamepadButton::North);
        bindings.Bind(Action::OpenWeaponWheel, GamepadButton::LeftShoulder);
        bindings.Bind(Action::ToggleFlashlight, GamepadButton::DPadUp);
        bindings.Bind(Action::OpenLetters, GamepadButton::DPadDown);
        bindings.Bind(Action::Pause, GamepadButton::Start);

        return bindings;
    }

    void InputBindings::Bind(Action action, InputBinding binding)
    {
        m_bindings[std::to_underlying(action)].push_back(binding);
    }

    void InputBindings::Unbind(Action action)
    {
        m_bindings[std::to_underlying(action)].clear();
    }

    void InputBindings::UnbindKeyboardAndMouse(Action action)
    {
        std::erase_if(m_bindings[std::to_underlying(action)], [](const InputBinding& binding)
        {
            return !std::holds_alternative<GamepadButton>(binding) && !std::holds_alternative<StickDirection>(binding);
        });
    }

    std::span<const InputBinding> InputBindings::GetBindings(Action action) const noexcept
    {
        return m_bindings[std::to_underlying(action)];
    }
}
