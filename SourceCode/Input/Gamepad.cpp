#include "Input/Gamepad.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <utility>

namespace Abomination::Input
{
    namespace
    {
        // A trigger counts as pressed from here, and as let go only below the second value: a finger resting near one
        // single threshold would press and release it many times a second.
        constexpr float TriggerPressPoint = 0.33f;
        constexpr float TriggerReleasePoint = 0.22f;

        // The platform layer casts the button number of SDL without checking it: paddles and other extra buttons have
        // greater numbers, which would go past the end of the arrays.
        bool IsKnownButton(GamepadButton button) noexcept
        {
            return std::to_underlying(button) < GamepadButtonCount;
        }
    }

    glm::vec2 ApplyStickDeadZone(glm::vec2 stick, float deadZone) noexcept
    {
        const float length = glm::length(stick);
        if (length <= deadZone || length <= 0.0f)
            return glm::vec2(0.0f);

        // For a dead zone of 0.2, a push of 0.2 is 0, 0.575 (half way to 0.95) is 0.5, and from 0.95 on it is 1.
        const float strength = glm::clamp((length - deadZone) / glm::max(StickFullPush - deadZone, 1e-3f), 0.0f, 1.0f);
        return stick / length * strength;
    }

    void Gamepad::StartFrame() noexcept
    {
        m_pressedButtons.reset();
        m_releasedButtons.reset();
    }

    void Gamepad::PressButton(GamepadButton button) noexcept
    {
        if (!IsKnownButton(button) || m_heldButtons[std::to_underlying(button)])
            return;
        m_heldButtons[std::to_underlying(button)] = true;
        m_pressedButtons[std::to_underlying(button)] = true;
    }

    void Gamepad::ReleaseButton(GamepadButton button) noexcept
    {
        if (!IsKnownButton(button) || !m_heldButtons[std::to_underlying(button)])
            return;
        m_heldButtons[std::to_underlying(button)] = false;
        m_releasedButtons[std::to_underlying(button)] = true;
    }

    void Gamepad::SetSticks(glm::vec2 left, glm::vec2 right) noexcept
    {
        m_leftStick = left;
        m_rightStick = right;
    }

    void Gamepad::SetTriggers(float left, float right) noexcept
    {
        UpdateTrigger(GamepadButton::LeftTrigger, left);
        UpdateTrigger(GamepadButton::RightTrigger, right);
    }

    void Gamepad::UpdateTrigger(GamepadButton trigger, float pull) noexcept
    {
        if (pull >= TriggerPressPoint)
            PressButton(trigger);
        else if (pull <= TriggerReleasePoint)
            ReleaseButton(trigger);
    }

    void Gamepad::ReleaseAll() noexcept
    {
        m_releasedButtons |= m_heldButtons;
        m_heldButtons.reset();
        m_leftStick = glm::vec2(0.0f);
        m_rightStick = glm::vec2(0.0f);
    }

    void Gamepad::SetDeadZone(float deadZone) noexcept
    {
        m_deadZone = deadZone;
    }

    void Gamepad::SetSticksSwapped(bool areSwapped) noexcept
    {
        m_areSticksSwapped = areSwapped;
    }

    bool Gamepad::AreSticksSwapped() const noexcept
    {
        return m_areSticksSwapped;
    }

    void Gamepad::SetKind(GamepadKind kind) noexcept
    {
        m_kind = kind;
    }

    GamepadKind Gamepad::GetKind() const noexcept
    {
        return m_kind;
    }

    bool Gamepad::IsButtonHeld(GamepadButton button) const noexcept
    {
        return IsKnownButton(button) && m_heldButtons[std::to_underlying(button)];
    }

    bool Gamepad::WasButtonPressed(GamepadButton button) const noexcept
    {
        return IsKnownButton(button) && m_pressedButtons[std::to_underlying(button)];
    }

    bool Gamepad::WasButtonReleased(GamepadButton button) const noexcept
    {
        return IsKnownButton(button) && m_releasedButtons[std::to_underlying(button)];
    }

    bool Gamepad::WasAnyButtonPressed() const noexcept
    {
        return m_pressedButtons.any();
    }

    glm::vec2 Gamepad::GetLeftStick() const noexcept
    {
        return ApplyStickDeadZone(m_areSticksSwapped ? m_rightStick : m_leftStick, m_deadZone);
    }

    glm::vec2 Gamepad::GetRightStick() const noexcept
    {
        return ApplyStickDeadZone(m_areSticksSwapped ? m_leftStick : m_rightStick, m_deadZone);
    }

    float Gamepad::GetStrength(StickDirection direction) const noexcept
    {
        const glm::vec2 stick = GetLeftStick();
        switch (direction)
        {
            case StickDirection::LeftStickUp:
                return glm::max(-stick.y, 0.0f);
            case StickDirection::LeftStickDown:
                return glm::max(stick.y, 0.0f);
            case StickDirection::LeftStickLeft:
                return glm::max(-stick.x, 0.0f);
            case StickDirection::LeftStickRight:
                return glm::max(stick.x, 0.0f);
        }
        return 0.0f;
    }
}
