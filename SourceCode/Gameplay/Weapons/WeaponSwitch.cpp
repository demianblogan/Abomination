#include "Gameplay/Weapons/WeaponSwitch.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace Abomination::Gameplay
{
    bool HasWeapon(const WeaponSwitch& weaponSwitch, WeaponSlot slot) noexcept
    {
        return weaponSwitch.owned[static_cast<std::size_t>(slot)];
    }

    void GiveWeapon(WeaponSwitch& weaponSwitch, WeaponSlot slot) noexcept
    {
        weaponSwitch.owned[static_cast<std::size_t>(slot)] = true;
        weaponSwitch.known[static_cast<std::size_t>(slot)] = true;
        RequestWeapon(weaponSwitch, slot);
    }

    void ResetWeapons(WeaponSwitch& weaponSwitch) noexcept
    {
        weaponSwitch = WeaponSwitch{.settings = weaponSwitch.settings, .known = weaponSwitch.known};
    }

    void ForgetWeapons(WeaponSwitch& weaponSwitch) noexcept
    {
        weaponSwitch.known = WeaponSwitch{}.known;
    }

    WeaponSlot StepWeapon(const WeaponSwitch& weaponSwitch, int steps) noexcept
    {
        // One slot at a time in the direction of the steps; a slot without a weapon is walked past and does not count. The
        // axe is always there, so every step ends.
        constexpr int Count = static_cast<int>(WeaponSlotCount);
        const int direction = steps < 0 ? -1 : 1;
        int index = static_cast<int>(weaponSwitch.wanted);
        for (int left = std::abs(steps); left > 0; --left)
        {
            do
                index = (index + direction + Count) % Count;
            while (!HasWeapon(weaponSwitch, static_cast<WeaponSlot>(index)));
        }
        return static_cast<WeaponSlot>(index);
    }

    void RequestWeapon(WeaponSwitch& weaponSwitch, WeaponSlot slot) noexcept
    {
        if (HasWeapon(weaponSwitch, slot))
            weaponSwitch.wanted = slot;
    }

    void TurnMouseWheel(WeaponSwitch& weaponSwitch, float notches) noexcept
    {
        weaponSwitch.wheelLeft += notches;
        // Whole notches towards zero: 1.7 is 1 (0.7 left), -1.2 is -1 (-0.2 left).
        const float whole = std::trunc(weaponSwitch.wheelLeft);
        if (whole == 0.0f)
            return;
        weaponSwitch.wheelLeft -= whole;
        RequestWeapon(weaponSwitch, StepWeapon(weaponSwitch, static_cast<int>(whole)));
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
