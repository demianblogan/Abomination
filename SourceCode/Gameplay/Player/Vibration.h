#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

// The vibration of the gamepad: what happens to the player is felt in the hands, and so are the steps through the menus.
namespace Abomination::Gameplay
{
    // What shakes the gamepad.
    enum class VibrationEvent : std::uint8_t
    {
        ShotgunShot,
        AxeHit,  // The axe lands on something: a wall or a body.
        Damage,  // A blow to the player: stronger for a bigger one.
        Landing, // The feet come down after a jump or a fall: stronger from higher.
        Death,
        WheelSegment, // Another segment of the weapon wheel pointed at: a light tick.
        MenuMove,     // A step in a menu: another item, another tab, a value changed. The lightest tick.
        MenuPress,    // An item of a menu chosen with A: a little stronger than a step.
        Pickup,       // Something picked up: a short light knock.

        // Not an event: their number. Must stay the last value.
        Count,
    };

    inline constexpr std::size_t VibrationEventCount = static_cast<std::size_t>(VibrationEvent::Count);

    // The names of the events for the sliders of the debug overlay and for the settings file, in their order.
    inline constexpr std::array<std::string_view, VibrationEventCount> VibrationEventNames = {
        "Shotgun shot", "Axe hit", "Damage", "Landing", "Death", "Weapon wheel", "Menu move", "Menu press",
        "Pickup"};
    inline constexpr std::array<std::string_view, VibrationEventCount> VibrationEventSettingsNames = {
        "shotgun_shot", "axe_hit", "damage", "landing", "death", "weapon_wheel", "menu_move", "menu_press",
        "pickup"};

    // How fast the two motors of a gamepad turn now, 0..1: the heavy one shakes it slowly and deeply, the light one buzzes.
    // They differ in the feeling, not in the side: both are always used together.
    struct VibrationLevels
    {
        float heavy = 0.0f;
        float light = 0.0f;
    };

    struct Vibration
    {
        // How strong each event is (0 none, 1 as strong as the motors can), tuned in the Gamepad tab of the Player window.
        // How long each lasts is set in Vibration.cpp.
        std::array<float, VibrationEventCount> strengths = {0.8f, 0.45f, 0.6f, 0.35f, 1.0f, 0.35f, 0.25f, 0.45f, 0.4f};

        // The vibration of an event going on: seconds since it started (negative: none), and how strong this one is
        // against the usual one.
        struct Playing
        {
            float time = -1.0f;
            float scale = 1.0f;
        };
        std::array<Playing, VibrationEventCount> playing{};

        // Tried from the debug overlay: felt although the mouse is in use, until it ends.
        bool isTried = false;
    };

    // The event happens: its vibration starts (again). scale: against the usual strength of the event.
    void StartVibration(Vibration& vibration, VibrationEvent event, float scale = 1.0f) noexcept;

    // Nothing vibrates any more (the player starts again).
    void StopVibration(Vibration& vibration) noexcept;

    // Once per frame (deltaTime: real seconds): how the motors turn now, the strongest of the events going on. With the game
    // paused only the menus are felt; what happened in the game waits, and goes on after the pause.
    [[nodiscard]] VibrationLevels UpdateVibration(Vibration& vibration, float deltaTime, bool isGamePaused = false) noexcept;
}
