#include "Gameplay/Weapons/WeaponSwitch.h"

#include <algorithm>
#include <cmath>

namespace Abomination::Gameplay
{
    WeaponSlot StepWeaponSlot(WeaponSlot slot, int steps) noexcept
    {
        constexpr int Count = static_cast<int>(WeaponSlotCount);
        // ((a % n) + n) % n: the remainder kept 0..n-1 for negative steps too.
        const int index = ((static_cast<int>(slot) + steps) % Count + Count) % Count;
        return static_cast<WeaponSlot>(index);
    }

    void RequestWeapon(WeaponSwitch& weaponSwitch, WeaponSlot slot) noexcept
    {
        weaponSwitch.wanted = slot;
    }

    void TurnWeaponWheel(WeaponSwitch& weaponSwitch, float notches) noexcept
    {
        weaponSwitch.wheelLeft += notches;
        // Whole notches towards zero: 1.7 is 1 (0.7 left), -1.2 is -1 (-0.2 left).
        const float whole = std::trunc(weaponSwitch.wheelLeft);
        if (whole == 0.0f)
            return;
        weaponSwitch.wheelLeft -= whole;
        RequestWeapon(weaponSwitch, StepWeaponSlot(weaponSwitch.wanted, static_cast<int>(whole)));
    }

    bool UpdateWeaponSwitch(WeaponSwitch& weaponSwitch, float deltaTime) noexcept
    {
        const WeaponSwitchSettings& settings = weaponSwitch.settings;
        if (weaponSwitch.wanted == weaponSwitch.held)
        {
            weaponSwitch.lowering =
                std::max(weaponSwitch.lowering - deltaTime / std::max(settings.raiseDuration, 1e-3f), 0.0f);
            return false;
        }

        weaponSwitch.lowering += deltaTime / std::max(settings.lowerDuration, 1e-3f);
        if (weaponSwitch.lowering < 1.0f)
            return false;

        weaponSwitch.lowering = 1.0f;
        weaponSwitch.held = weaponSwitch.wanted;
        return true;
    }

    bool IsWeaponReady(const WeaponSwitch& weaponSwitch) noexcept
    {
        return weaponSwitch.wanted == weaponSwitch.held && weaponSwitch.lowering <= 0.0f;
    }

    float CalculateWeaponSwitchDrop(const WeaponSwitch& weaponSwitch) noexcept
    {
        // Smoothstep: 3t^2 - 2t^3, slow at both ends.
        const float t = std::clamp(weaponSwitch.lowering, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t) * weaponSwitch.settings.lowerDistance;
    }
}
