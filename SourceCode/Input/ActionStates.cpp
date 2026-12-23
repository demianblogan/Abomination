#include "Input/ActionStates.h"

#include "Input/InputBindings.h"
#include "Input/InputDevices.h"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <variant>

namespace Abomination::Input
{
    namespace
    {
        // True if the input is held now, or was pressed during this frame. The second part matters for a very quick
        // tap: a key pressed and released between two frames is no longer held, but the press still has to count.
        // Not for a stick: it has a strength instead (see CalculateStrength).
        bool IsBindingActive(const InputBinding& binding, const InputDevices& devices) noexcept
        {
            if (const Key* key = std::get_if<Key>(&binding); key != nullptr)
                return devices.keyboard.IsKeyHeld(*key) || devices.keyboard.WasKeyPressed(*key);

            // The modifier only has to be held; the key starts the action. Holding Alt and then pressing Enter works, and so
            // does pressing both in the same frame (a press also marks the key as held).
            if (const KeyCombination* combination = std::get_if<KeyCombination>(&binding); combination != nullptr)
                return devices.keyboard.IsKeyHeld(combination->modifier) &&
                       (devices.keyboard.IsKeyHeld(combination->key) || devices.keyboard.WasKeyPressed(combination->key));

            if (const GamepadButton* button = std::get_if<GamepadButton>(&binding); button != nullptr)
                return devices.gamepad.IsButtonHeld(*button) || devices.gamepad.WasButtonPressed(*button);

            const MouseButton* button = std::get_if<MouseButton>(&binding);
            return button != nullptr && (devices.mouse.IsButtonHeld(*button) || devices.mouse.WasButtonPressed(*button));
        }

        // How strongly the action is asked for: 1 by a key or a button, as far as it is pushed by a stick; the strongest of
        // its inputs counts.
        float CalculateStrength(Action action, const InputDevices& devices, const InputBindings& bindings) noexcept
        {
            float strength = 0.0f;
            for (const InputBinding& binding : bindings.GetBindings(action))
            {
                if (const StickDirection* direction = std::get_if<StickDirection>(&binding); direction != nullptr)
                    strength = std::max(strength, devices.gamepad.GetStrength(*direction));
                else if (IsBindingActive(binding, devices))
                    return 1.0f;
            }
            return strength;
        }
    }

    void ActionStates::Update(const InputDevices& devices, const InputBindings& bindings) noexcept
    {
        for (std::size_t index = 0; index < ActionCount; ++index)
        {
            const auto action = static_cast<Action>(index);
            const bool wasActive = m_activeActions[index];
            m_strengths[index] = CalculateStrength(action, devices, bindings);
            const bool isActive = m_strengths[index] > 0.0f;

            // Started and stopped are found by comparing with the previous frame, not by looking at "pressed" flags of
            // the inputs: with two bindings (W and Up) pressing the second one while the first is held must not start
            // the action again.
            m_activeActions[index] = isActive;
            m_startedActions[index] = isActive && !wasActive;
            m_stoppedActions[index] = !isActive && wasActive;
        }
    }

    void ActionStates::SetActionActive(Action action, bool isActive) noexcept
    {
        const std::size_t index = std::to_underlying(action);
        const bool wasActive = m_activeActions[index];
        m_strengths[index] = isActive ? 1.0f : 0.0f;
        m_activeActions[index] = isActive;
        m_startedActions[index] = isActive && !wasActive;
        m_stoppedActions[index] = !isActive && wasActive;
    }

    bool ActionStates::IsActionActive(Action action) const noexcept
    {
        return m_activeActions[std::to_underlying(action)];
    }

    bool ActionStates::WasActionStarted(Action action) const noexcept
    {
        return m_startedActions[std::to_underlying(action)];
    }

    bool ActionStates::WasActionStopped(Action action) const noexcept
    {
        return m_stoppedActions[std::to_underlying(action)];
    }

    float ActionStates::GetAxis(Action positive, Action negative) const noexcept
    {
        // Subtracting lets opposite actions cancel each other out.
        return m_strengths[std::to_underlying(positive)] - m_strengths[std::to_underlying(negative)];
    }
}
