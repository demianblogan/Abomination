#include "Gameplay/Weapons/WeaponWheel.h"

#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    namespace
    {
        // A player with the axe in the hands, the shotgun found, the wheel and shells.
        entt::entity MakePlayer(entt::registry& registry, int shells)
        {
            const entt::entity player = registry.create();
            GiveWeapon(registry.emplace<WeaponSwitch>(player), WeaponSlot::Shotgun);
            RequestWeapon(registry.get<WeaponSwitch>(player), WeaponSlot::Axe);
            registry.emplace<WeaponWheel>(player);
            Ammo& ammo = registry.emplace<Ammo>(player);
            AddAmmo(ammo, AmmoType::Shells, shells);
            return player;
        }
    }

    // The first segment is centered at the top, the next ones follow clockwise; the dead zone points at nothing.
    TEST(WeaponWheel, PointsAtTheSegmentInTheDirectionOfThePointer)
    {
        EXPECT_EQ(FindPointedSegment({0.0f, -50.0f}, 20.0f), 0) << "up";
        EXPECT_EQ(FindPointedSegment({-10.0f, -50.0f}, 20.0f), 0) << "a little left of up";
        EXPECT_EQ(FindPointedSegment({40.0f, -40.0f}, 20.0f), 1) << "up and right";
        EXPECT_EQ(FindPointedSegment({50.0f, 0.0f}, 20.0f), 2) << "right";
        EXPECT_EQ(FindPointedSegment({0.0f, 50.0f}, 20.0f), 4) << "down";
        EXPECT_EQ(FindPointedSegment({-40.0f, -40.0f}, 20.0f), 7) << "up and left";
        EXPECT_EQ(FindPointedSegment({5.0f, -5.0f}, 20.0f), std::nullopt) << "the dead zone";
    }

    // Open, the weapon in the hands is chosen until the mouse points elsewhere; letting go takes the one pointed at.
    TEST(WeaponWheel, LettingGoTakesTheWeaponPointedAt)
    {
        entt::registry registry;
        const entt::entity player = MakePlayer(registry, 10);
        WeaponWheel& wheel = registry.get<WeaponWheel>(player);

        UpdateWeaponWheel(wheel, registry, player, true, {0.0f, 0.0f}, 0.016f);
        EXPECT_TRUE(wheel.isOpen);
        EXPECT_EQ(wheel.chosen, FindSegmentOfWeapon(WeaponSlot::Axe));

        EXPECT_TRUE(UpdateWeaponWheel(wheel, registry, player, true, {40.0f, -40.0f}, 0.016f)) << "the choice changed";
        EXPECT_EQ(wheel.chosen, FindSegmentOfWeapon(WeaponSlot::Shotgun));

        UpdateWeaponWheel(wheel, registry, player, false, {0.0f, 0.0f}, 0.016f);
        EXPECT_FALSE(wheel.isOpen);
        EXPECT_EQ(registry.get<WeaponSwitch>(player).wanted, WeaponSlot::Shotgun);
    }

    // A weapon with no ammunition and a segment with no weapon are not taken.
    TEST(WeaponWheel, NeitherAnEmptyWeaponNorAnEmptySegmentIsTaken)
    {
        entt::registry registry;
        const entt::entity player = MakePlayer(registry, 0);
        WeaponWheel& wheel = registry.get<WeaponWheel>(player);
        EXPECT_EQ(FindSegmentState(registry, player, FindSegmentOfWeapon(WeaponSlot::Shotgun)),
                  WeaponWheelSegmentState::Empty);
        EXPECT_EQ(FindSegmentState(registry, player, FindSegmentOfWeapon(WeaponSlot::Axe)), WeaponWheelSegmentState::Ready);
        EXPECT_EQ(FindSegmentState(registry, player, 5), WeaponWheelSegmentState::Locked);

        UpdateWeaponWheel(wheel, registry, player, true, {40.0f, -40.0f}, 0.016f);
        UpdateWeaponWheel(wheel, registry, player, false, {0.0f, 0.0f}, 0.016f);
        EXPECT_EQ(registry.get<WeaponSwitch>(player).wanted, WeaponSlot::Axe) << "the shotgun has no shells";

        UpdateWeaponWheel(wheel, registry, player, true, {0.0f, 50.0f}, 0.016f);
        UpdateWeaponWheel(wheel, registry, player, false, {0.0f, 0.0f}, 0.016f);
        EXPECT_EQ(registry.get<WeaponSwitch>(player).wanted, WeaponSlot::Axe) << "no weapon down there";
    }

    // A weapon not found yet is not taken, whatever ammunition there is for it.
    TEST(WeaponWheel, AWeaponNotFoundIsLocked)
    {
        entt::registry registry;
        const entt::entity player = MakePlayer(registry, 10);
        WeaponSwitch& weaponSwitch = registry.get<WeaponSwitch>(player);
        weaponSwitch = WeaponSwitch{};
        WeaponWheel& wheel = registry.get<WeaponWheel>(player);
        EXPECT_EQ(FindSegmentState(registry, player, FindSegmentOfWeapon(WeaponSlot::Shotgun)),
                  WeaponWheelSegmentState::Locked);

        UpdateWeaponWheel(wheel, registry, player, true, {40.0f, -40.0f}, 0.016f);
        UpdateWeaponWheel(wheel, registry, player, false, {0.0f, 0.0f}, 0.016f);
        EXPECT_EQ(weaponSwitch.wanted, WeaponSlot::Axe);

        // Found once, it is grey after a restart, whatever ammunition there is, and unknown again in a new campaign.
        GiveWeapon(weaponSwitch, WeaponSlot::Shotgun);
        const int segment = FindSegmentOfWeapon(WeaponSlot::Shotgun);
        EXPECT_EQ(FindSegmentState(registry, player, segment), WeaponWheelSegmentState::Ready);
        ResetWeapons(weaponSwitch);
        EXPECT_EQ(FindSegmentState(registry, player, segment), WeaponWheelSegmentState::Empty);
        ForgetWeapons(weaponSwitch);
        EXPECT_EQ(FindSegmentState(registry, player, segment), WeaponWheelSegmentState::Locked);
    }

    // The pointer goes no farther than its reach, so moving the mouse back answers at once.
    TEST(WeaponWheel, ThePointerStaysWithinItsReach)
    {
        entt::registry registry;
        const entt::entity player = MakePlayer(registry, 10);
        WeaponWheel& wheel = registry.get<WeaponWheel>(player);

        UpdateWeaponWheel(wheel, registry, player, true, {1000.0f, 0.0f}, 0.016f);
        EXPECT_NEAR(wheel.pointer.x, wheel.settings.pointerReach, 1e-4f);
        UpdateWeaponWheel(wheel, registry, player, true, {-2.0f * wheel.settings.pointerReach, 0.0f}, 0.016f);
        EXPECT_EQ(wheel.chosen, 6) << "left, at once";
    }

    // The stick of the gamepad points at a segment directly; let go, it leaves the choice as it is.
    TEST(WeaponWheel, TheStickPointsAtASegment)
    {
        entt::registry registry;
        const entt::entity player = MakePlayer(registry, 10);
        WeaponWheel& wheel = registry.get<WeaponWheel>(player);

        UpdateWeaponWheel(wheel, registry, player, true, {}, 0.016f, {0.7f, -0.7f});
        EXPECT_EQ(wheel.chosen, 1) << "right and up: the shotgun";
        UpdateWeaponWheel(wheel, registry, player, true, {}, 0.016f, {-0.3f, 0.3f});
        EXPECT_EQ(wheel.chosen, 1) << "springing back past the middle";
        UpdateWeaponWheel(wheel, registry, player, false, {}, 0.016f);
        EXPECT_EQ(registry.get<WeaponSwitch>(player).wanted, WeaponSlot::Shotgun);
    }

    // The game slows down as the wheel opens and comes back to its speed as it closes.
    TEST(WeaponWheel, SlowsTheGameWhileOpen)
    {
        entt::registry registry;
        const entt::entity player = MakePlayer(registry, 10);
        WeaponWheel& wheel = registry.get<WeaponWheel>(player);
        EXPECT_EQ(CalculateWeaponWheelTimeScale(wheel), 1.0f);

        UpdateWeaponWheel(wheel, registry, player, true, {}, wheel.settings.openDuration * 0.5f);
        const float halfway = CalculateWeaponWheelTimeScale(wheel);
        EXPECT_LT(halfway, 1.0f);
        EXPECT_GT(halfway, wheel.settings.slowTimeScale);

        UpdateWeaponWheel(wheel, registry, player, true, {}, wheel.settings.openDuration);
        EXPECT_NEAR(CalculateWeaponWheelTimeScale(wheel), wheel.settings.slowTimeScale, 1e-5f);

        UpdateWeaponWheel(wheel, registry, player, false, {}, wheel.settings.closeDuration);
        EXPECT_EQ(CalculateWeaponWheelTimeScale(wheel), 1.0f);
    }

    TEST(WeaponWheel, HoverSoundsGoUpAMajorScaleRoundTheWheel)
    {
        // The first segment as recorded, the fifth a fifth higher (sol: 7 semitones), the eighth an octave higher.
        EXPECT_FLOAT_EQ(CalculateWheelHoverPitch(0), 1.0f);
        EXPECT_NEAR(CalculateWheelHoverPitch(4), 1.4983f, 1e-4f);
        EXPECT_FLOAT_EQ(CalculateWheelHoverPitch(7), 2.0f);
        for (int segment = 1; segment < WeaponWheelSegmentCount; ++segment)
            EXPECT_GT(CalculateWheelHoverPitch(segment), CalculateWheelHoverPitch(segment - 1));
    }
}
