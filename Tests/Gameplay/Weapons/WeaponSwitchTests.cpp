#include "Gameplay/Weapons/WeaponSwitch.h"

#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    namespace
    {
        // The axe in the hands, the shotgun found.
        WeaponSwitch MakeArmed()
        {
            WeaponSwitch weaponSwitch;
            weaponSwitch.owned.fill(true);
            return weaponSwitch;
        }
    }

    TEST(WeaponSwitch, StepsRoundTheList)
    {
        WeaponSwitch weaponSwitch = MakeArmed();
        EXPECT_EQ(StepWeapon(weaponSwitch, 1), WeaponSlot::Shotgun);
        EXPECT_EQ(StepWeapon(weaponSwitch, -1), WeaponSlot::Shotgun);
        EXPECT_EQ(StepWeapon(weaponSwitch, 2), WeaponSlot::Axe);
        EXPECT_EQ(StepWeapon(weaponSwitch, -3), WeaponSlot::Shotgun);
        weaponSwitch.wanted = WeaponSlot::Shotgun;
        EXPECT_EQ(StepWeapon(weaponSwitch, 1), WeaponSlot::Axe);
    }

    // At the start there is the axe alone: neither a key nor the mouse wheel leads to the shotgun.
    TEST(WeaponSwitch, AWeaponNotFoundCannotBeTaken)
    {
        WeaponSwitch weaponSwitch;
        EXPECT_TRUE(HasWeapon(weaponSwitch, WeaponSlot::Axe));
        EXPECT_FALSE(HasWeapon(weaponSwitch, WeaponSlot::Shotgun));

        RequestWeapon(weaponSwitch, WeaponSlot::Shotgun);
        EXPECT_EQ(weaponSwitch.wanted, WeaponSlot::Axe);
        TurnMouseWheel(weaponSwitch, 1.0f);
        EXPECT_EQ(weaponSwitch.wanted, WeaponSlot::Axe);
        TurnMouseWheel(weaponSwitch, -3.0f);
        EXPECT_EQ(weaponSwitch.wanted, WeaponSlot::Axe);
    }

    // Found, it comes into the hands as if chosen: the axe goes down first, then the shotgun comes up.
    TEST(WeaponSwitch, AWeaponFoundIsTakenIntoTheHands)
    {
        WeaponSwitch weaponSwitch;
        GiveWeapon(weaponSwitch, WeaponSlot::Shotgun);
        EXPECT_TRUE(HasWeapon(weaponSwitch, WeaponSlot::Shotgun));
        EXPECT_EQ(weaponSwitch.held, WeaponSlot::Axe) << "still going down";
        EXPECT_TRUE(UpdateWeaponSwitch(weaponSwitch, weaponSwitch.settings.lowerDuration * 1.1f));
        EXPECT_EQ(weaponSwitch.held, WeaponSlot::Shotgun);
        EXPECT_FLOAT_EQ(weaponSwitch.lowering, 1.0f) << "comes up from below";
    }

    TEST(WeaponSwitch, TheResetLeavesTheAxeAloneAndKeepsTheSettings)
    {
        WeaponSwitch weaponSwitch;
        weaponSwitch.settings.lowerDuration = 0.5f;
        GiveWeapon(weaponSwitch, WeaponSlot::Shotgun);
        UpdateWeaponSwitch(weaponSwitch, 1.0f);
        ResetWeapons(weaponSwitch);
        EXPECT_FALSE(HasWeapon(weaponSwitch, WeaponSlot::Shotgun));
        EXPECT_EQ(weaponSwitch.held, WeaponSlot::Axe);
        EXPECT_TRUE(IsWeaponReady(weaponSwitch));
        EXPECT_FLOAT_EQ(weaponSwitch.settings.lowerDuration, 0.5f);
    }

    // Down in lowerDuration, swapped at the bottom (once), up again in raiseDuration.
    TEST(WeaponSwitch, LowersSwapsAndRaises)
    {
        WeaponSwitch weaponSwitch = MakeArmed();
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
        WeaponSwitch weaponSwitch = MakeArmed();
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
        WeaponSwitch weaponSwitch = MakeArmed();
        TurnMouseWheel(weaponSwitch, 0.4f);
        EXPECT_EQ(weaponSwitch.wanted, WeaponSlot::Axe);
        TurnMouseWheel(weaponSwitch, 0.7f);
        EXPECT_EQ(weaponSwitch.wanted, WeaponSlot::Shotgun);
        EXPECT_NEAR(weaponSwitch.wheelLeft, 0.1f, 1e-5f);
        TurnMouseWheel(weaponSwitch, -2.3f);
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
