#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace Abomination::Gameplay
{
    // The weapons of the player, in the order of their keys (1, 2, ...) and of the mouse wheel.
    enum class WeaponSlot : std::uint8_t
    {
        Axe,
        Shotgun,
    };
    inline constexpr std::size_t WeaponSlotCount = 2;

    // The names of the slots, in their order: for the debug overlay and the settings files.
    inline constexpr std::array<std::string_view, WeaponSlotCount> WeaponSlotNames = {"Axe", "Shotgun"};

    // How a weapon is put away and the next one taken out: down out of sight, then the other one up.
    struct WeaponSwitchSettings
    {
        // Seconds to lower the weapon all the way, and to raise the next one.
        float lowerDuration = 0.16f;
        float raiseDuration = 0.22f;

        // How far down a lowered weapon is (meters below where it is held): out of sight.
        float lowerDistance = 0.35f;
    };

    // Component of the player: which weapon is in the hands, which one they want, and how far the one in the hands is
    // lowered. Asking for another weapon lowers the one in the hands; at the bottom it is swapped (held becomes wanted,
    // the model changes, see UpdateWeaponViewModel) and the new one comes up. Asking again while it goes down only changes
    // which comes up; asking for the one in the hands while it goes down brings it back up.
    struct WeaponSwitch
    {
        WeaponSwitchSettings settings;
        WeaponSlot held = WeaponSlot::Axe;
        WeaponSlot wanted = WeaponSlot::Axe;

        // Which weapons the player has: the axe from the start, the others once they are found (see GiveWeapon). The ones
        // they do not have cannot be asked for.
        std::array<bool, WeaponSlotCount> owned{true, false};

        // Which weapons the player has found at least once in this campaign, kept when the level restarts: the wheel shows
        // no others, so nobody learns from it what is still to come. It lives as long as the game runs, for now; it goes
        // into the saves with them (0.7).
        std::array<bool, WeaponSlotCount> known{true, false};

        // 0 held up, 1 all the way down.
        float lowering = 0.0f;

        // The turns of the mouse wheel not yet used: a precise wheel or a touchpad gives fractions of a notch, and a weapon
        // changes with every whole notch.
        float wheelLeft = 0.0f;
    };

    // Whether the player has the weapon of slot.
    [[nodiscard]] bool HasWeapon(const WeaponSwitch& weaponSwitch, WeaponSlot slot) noexcept;

    // The player finds the weapon of slot, and takes it into the hands as if they had chosen it.
    void GiveWeapon(WeaponSwitch& weaponSwitch, WeaponSlot slot) noexcept;

    // The start of the level again: the axe alone, up in the hands. The tuned settings and the weapons known are kept.
    void ResetWeapons(WeaponSwitch& weaponSwitch) noexcept;

    // A new campaign: no weapon but the axe is known.
    void ForgetWeapons(WeaponSwitch& weaponSwitch) noexcept;

    // The weapon steps weapons away from the one asked for last, round the list of those the player has: 1 is the next, -1
    // the one before.
    [[nodiscard]] WeaponSlot StepWeapon(const WeaponSwitch& weaponSwitch, int steps) noexcept;

    // Asks for the weapon of slot (a key: 1 the axe, 2 the shotgun). Nothing happens if the player does not have it.
    void RequestWeapon(WeaponSwitch& weaponSwitch, WeaponSlot slot) noexcept;

    // Adds wheel notches of the mouse wheel (positive away from the player: the next weapon) and asks for the weapon a
    // whole number of them leads to, counted from the one asked for last.
    void TurnMouseWheel(WeaponSwitch& weaponSwitch, float notches) noexcept;

    // Once per frame (deltaTime, seconds): lowers the weapon in the hands or raises it. Returns true in the frame the
    // weapon in the hands changed (at the bottom).
    bool UpdateWeaponSwitch(WeaponSwitch& weaponSwitch, float deltaTime) noexcept;

    // Whether the weapon in the hands is up and staying there: it may be used.
    [[nodiscard]] bool IsWeaponReady(const WeaponSwitch& weaponSwitch) noexcept;

    // How far below where it is held the weapon is drawn now (meters): eased, so it starts and stops softly.
    [[nodiscard]] float CalculateWeaponSwitchDrop(const WeaponSwitch& weaponSwitch) noexcept;
}
