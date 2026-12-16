#include "Gameplay/Weapons/WeaponSwitch.h"

#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    TEST(WeaponSwitch, StepsRoundTheList)
    {
        EXPECT_EQ(StepWeaponSlot(WeaponSlot::Axe, 1), WeaponSlot::Shotgun);
        EXPECT_EQ(StepWeaponSlot(WeaponSlot::Shotgun, 1), WeaponSlot::Axe);
        EXPECT_EQ(StepWeaponSlot(WeaponSlot::Axe, -1), WeaponSlot::Shotgun);
        EXPECT_EQ(StepWeaponSlot(WeaponSlot::Axe, 2), WeaponSlot::Axe);
        EXPECT_EQ(StepWeaponSlot(WeaponSlot::Axe, -3), WeaponSlot::Shotgun);
    }

    // Down in lowerDuration, swapped at the bottom (once), up again in raiseDuration.
    TEST(WeaponSwitch, LowersSwapsAndRaises)
    {
        WeaponSwitch weaponSwitch;
        weaponSwitch.settings.lowerDuration = 0.2f;
        weaponSwitch.settings.raiseDuration = 0.4f;
        RequestWeapon(weaponSwitch, WeaponSlot::Shotgun);
        EXPECT_FALSE(IsWeaponReady(weaponSwitch));

        EXPECT_FALSE(UpdateWeaponSwitch(weaponSwitch, 0.1f));
        EXPECT_FLOAT_EQ(weaponSwitch.lowering, 0.5f);
        EXPECT_EQ(weaponSwitch.held, WeaponSlot::Axe);

        EXPECT_TRUE(UpdateWeaponSwitch(weaponSwitch, 0.15f));
        EXPECT_EQ(weaponSwitch.held, WeaponSlot::Shotgun);
        EXPECT_FLOAT_EQ(weaponSwitch.lowering, 1.0f);

        EXPECT_FALSE(UpdateWeaponSwitch(weaponSwitch, 0.2f));
        EXPECT_FLOAT_EQ(weaponSwitch.lowering, 0.5f);
        EXPECT_FALSE(IsWeaponReady(weaponSwitch));
        EXPECT_FALSE(UpdateWeaponSwitch(weaponSwitch, 0.3f));
        EXPECT_TRUE(IsWeaponReady(weaponSwitch));
    }

    // Asking for the weapon in the hands while it goes down brings it back up, never swapped.
    TEST(WeaponSwitch, ChangingTheMindBringsItBack)
    {
        WeaponSwitch weaponSwitch;
        RequestWeapon(weaponSwitch, WeaponSlot::Shotgun);
        UpdateWeaponSwitch(weaponSwitch, weaponSwitch.settings.lowerDuration * 0.5f);
        RequestWeapon(weaponSwitch, WeaponSlot::Axe);
        for (int frame = 0; frame < 100; ++frame)
            EXPECT_FALSE(UpdateWeaponSwitch(weaponSwitch, 0.01f));
        EXPECT_EQ(weaponSwitch.held, WeaponSlot::Axe);
        EXPECT_TRUE(IsWeaponReady(weaponSwitch));
    }

    // Fractions of a notch add up; a whole notch steps once, two notches twice (round the list: back to the axe).
    TEST(WeaponSwitch, TheWheelStepsByWholeNotches)
    {
        WeaponSwitch weaponSwitch;
        TurnWeaponWheel(weaponSwitch, 0.4f);
        EXPECT_EQ(weaponSwitch.wanted, WeaponSlot::Axe);
        TurnWeaponWheel(weaponSwitch, 0.7f);
        EXPECT_EQ(weaponSwitch.wanted, WeaponSlot::Shotgun);
        EXPECT_NEAR(weaponSwitch.wheelLeft, 0.1f, 1e-5f);
        TurnWeaponWheel(weaponSwitch, -2.3f);
        EXPECT_EQ(weaponSwitch.wanted, WeaponSlot::Shotgun);
    }

    TEST(WeaponSwitch, TheDropIsEasedToTheLowerDistance)
    {
        WeaponSwitch weaponSwitch;
        EXPECT_FLOAT_EQ(CalculateWeaponSwitchDrop(weaponSwitch), 0.0f);
        weaponSwitch.lowering = 0.5f;
        EXPECT_FLOAT_EQ(CalculateWeaponSwitchDrop(weaponSwitch), 0.5f * weaponSwitch.settings.lowerDistance);
        weaponSwitch.lowering = 1.0f;
        EXPECT_FLOAT_EQ(CalculateWeaponSwitchDrop(weaponSwitch), weaponSwitch.settings.lowerDistance);
    }
}
