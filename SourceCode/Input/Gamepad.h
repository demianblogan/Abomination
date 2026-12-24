#pragma once

#include <glm/vec2.hpp>

#include <bitset>
#include <cstddef>
#include <cstdint>

namespace Abomination::Input
{
    // The buttons of a gamepad by their places, not by the signs on them: South is A on an Xbox controller and the cross on
    // a DualSense, so the same bindings suit both. The values up to DPadRight are the numbers SDL uses, so an SDL button
    // converts with a cast (checked with static_asserts in Platform/Gamepads.cpp).
    enum class GamepadButton : std::uint8_t
    {
        South = 0,  // A
        East = 1,   // B
        West = 2,   // X
        North = 3,  // Y
        Back = 4,   // The small button left of the middle (two squares: View)
        Guide = 5,  // The big button with the logo; Windows takes it for itself
        Start = 6,  // The small button right of the middle (three lines: Menu)
        LeftStick = 7, // The stick pressed down
        RightStick = 8,
        LeftShoulder = 9, // LB
        RightShoulder = 10,
        DPadUp = 11,
        DPadDown = 12,
        DPadLeft = 13,
        DPadRight = 14,

        // The triggers, counted as buttons too: held from a third of the way (see Gamepad::SetTriggers).
        LeftTrigger = 15,
        RightTrigger = 16,
    };

    inline constexpr std::size_t GamepadButtonCount = 17;

    // The four ways the left stick is pushed, as inputs of actions: each has a strength from 0 to 1, so the player walks
    // slowly with the stick pushed a little (see ActionStates::GetAxis).
    enum class StickDirection : std::uint8_t
    {
        LeftStickUp,
        LeftStickDown,
        LeftStickLeft,
        LeftStickRight,
    };

    // Whose signs are on the gamepad: the pictures of it show the one in the hands (see UI::GamepadLetter). The game itself
    // is played the same with every kind.
    enum class GamepadKind : std::uint8_t
    {
        // Any other kind as well: most of them are made like it.
        Xbox,
        PlayStation,
    };

    // How far a stick at rest may be off its middle by default, as a share of its whole way. No stick returns exactly to
    // the middle, an old one least of all: without a dead zone the view would creep by itself.
    inline constexpr float DefaultStickDeadZone = 0.18f;

    // A stick is taken for fully pushed at this share of its way: worn ones do not reach the very edge everywhere.
    inline constexpr float StickFullPush = 0.95f;

    // A stick as the game uses it, from where it really stands (each axis -1..1): nothing inside the dead zone, then
    // growing evenly from 0 at its edge to 1 at StickFullPush. The dead zone is round (it looks at the distance from the
    // middle, not at each axis alone), so the direction of the push never changes.
    [[nodiscard]] glm::vec2 ApplyStickDeadZone(glm::vec2 stick, float deadZone) noexcept;

    // State of the gamepad for the current frame. Like Keyboard and Mouse, it is filled by the platform layer
    // (Platform::Gamepads) and only read by the game; it knows nothing about SDL.
    //
    //   buttons  - held / pressed this frame / released this frame, the same states as keys;
    //   sticks   - where they are pushed now, the dead zone applied: +X is right, +Y is DOWN, as for the mouse;
    //              the length is at most 1.
    class Gamepad
    {
    public:
        // Starts a new frame: pressed/released flags are cleared, the rest stays.
        void StartFrame() noexcept;

        void PressButton(GamepadButton button) noexcept;
        void ReleaseButton(GamepadButton button) noexcept;

        // Where the sticks stand (each axis -1..1) and how far the triggers are pulled (0..1), as the device says.
        void SetSticks(glm::vec2 left, glm::vec2 right) noexcept;
        void SetTriggers(float left, float right) noexcept;

        // Lets go of everything: the window lost the focus, or the gamepad is gone.
        void ReleaseAll() noexcept;

        // See DefaultStickDeadZone.
        void SetDeadZone(float deadZone) noexcept;

        // The sticks change places for the whole game: the left one is read as the right one and the other way round.
        void SetSticksSwapped(bool areSwapped) noexcept;
        [[nodiscard]] bool AreSticksSwapped() const noexcept;

        void SetKind(GamepadKind kind) noexcept;
        [[nodiscard]] GamepadKind GetKind() const noexcept;

        [[nodiscard]] bool IsButtonHeld(GamepadButton button) const noexcept;
        [[nodiscard]] bool WasButtonPressed(GamepadButton button) const noexcept;
        [[nodiscard]] bool WasButtonReleased(GamepadButton button) const noexcept;

        // Some button (or trigger) went down in this frame.
        [[nodiscard]] bool WasAnyButtonPressed() const noexcept;

        [[nodiscard]] glm::vec2 GetLeftStick() const noexcept;
        [[nodiscard]] glm::vec2 GetRightStick() const noexcept;

        // How far the left stick is pushed that way (0..1).
        [[nodiscard]] float GetStrength(StickDirection direction) const noexcept;

    private:
        void UpdateTrigger(GamepadButton trigger, float pull) noexcept;

        // One bit per button; the index is the numeric value of GamepadButton.
        std::bitset<GamepadButtonCount> m_heldButtons;
        std::bitset<GamepadButtonCount> m_pressedButtons;
        std::bitset<GamepadButtonCount> m_releasedButtons;

        // As the device says, without the dead zone.
        glm::vec2 m_leftStick{0.0f};
        glm::vec2 m_rightStick{0.0f};
        float m_deadZone = DefaultStickDeadZone;
        bool m_areSticksSwapped = false;
        GamepadKind m_kind = GamepadKind::Xbox;
    };
}
