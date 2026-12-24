#include "Gameplay/Pickups/PickupKinds.h"
#include "Gameplay/Pickups/Pickups.h"
#include "World/PlayerStart.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        const PickupKind& GetKind(std::string_view className)
        {
            return GetPickupKinds()[FindPickupKind(className).value()];
        }

        // The middle of the player standing on the floor at this place.
        glm::vec3 StandAt(float x, float y, float z)
        {
            return {x, y + static_cast<float>(World::PlayerHalfExtents.y), z};
        }
    }

    TEST(PickupKinds, AreFoundByTheirClass)
    {
        for (std::size_t index = 0; index < GetPickupKinds().size(); ++index)
            EXPECT_EQ(FindPickupKind(GetPickupKinds()[index].className), index);
        EXPECT_FALSE(FindPickupKind("pickup_nothing").has_value());
    }

    TEST(PickupKinds, GiveMoreTheLargerTheyAre)
    {
        EXPECT_EQ(GetKind("pickup_health_small").amount, 25);
        EXPECT_EQ(GetKind("pickup_health_medium").amount, 50);
        EXPECT_EQ(GetKind("pickup_health_large").amount, 100);
        EXPECT_EQ(GetKind("pickup_armor_small").amount, 25);
        EXPECT_EQ(GetKind("pickup_armor_medium").amount, 50);
        EXPECT_EQ(GetKind("pickup_armor_large").amount, 100);
    }

    TEST(PickupKinds, HealthIsLeftAtFullHealth)
    {
        const PickupKind& kind = GetKind("pickup_health_small");
        EXPECT_FALSE(CanTakePickup(kind, Health{.current = 100.0f}, Armor{}, Ammo{}, WeaponSwitch{}));
        EXPECT_TRUE(CanTakePickup(kind, Health{.current = 99.0f}, Armor{}, Ammo{}, WeaponSwitch{}));
    }

    TEST(PickupKinds, ArmorIsLeftAtFullArmor)
    {
        const PickupKind& kind = GetKind("pickup_armor_large");
        EXPECT_TRUE(CanTakePickup(kind, Health{}, Armor{.current = 60.0f}, Ammo{}, WeaponSwitch{}));
        EXPECT_FALSE(CanTakePickup(kind, Health{}, Armor{.current = 100.0f}, Ammo{}, WeaponSwitch{}));
    }

    TEST(PickupKinds, ShellsAreLeftWhenNoMoreCanBeCarried)
    {
        const PickupKind& kind = GetKind("pickup_shells");
        Ammo ammo;
        EXPECT_TRUE(CanTakePickup(kind, Health{}, Armor{}, ammo, WeaponSwitch{}));
        ammo.counts = ammo.maximums;
        EXPECT_FALSE(CanTakePickup(kind, Health{}, Armor{}, ammo, WeaponSwitch{}));
    }

    // There is one shotgun in the game; laid out again by the developer, a second one stays where it lies.
    TEST(PickupKinds, TheShotgunIsTakenOnce)
    {
        const PickupKind& kind = GetKind("pickup_shotgun");
        Ammo ammo;
        ammo.counts = ammo.maximums;
        WeaponSwitch weapons;
        EXPECT_TRUE(CanTakePickup(kind, Health{}, Armor{}, ammo, weapons)) << "full of shells, but without the weapon";
        GiveWeapon(weapons, WeaponSlot::Shotgun);
        EXPECT_FALSE(CanTakePickup(kind, Health{}, Armor{}, Ammo{}, weapons));
    }

    TEST(PickupKinds, TheDeadTakeNothing)
    {
        for (const PickupKind& kind : GetPickupKinds())
            EXPECT_FALSE(CanTakePickup(kind, Health{.current = 0.0f}, Armor{}, Ammo{}, WeaponSwitch{})) << kind.className;
    }

    TEST(Pickups, AreTakenByWalkingIntoThem)
    {
        const glm::vec3 floor(4.0f, 1.0f, -2.0f);
        const glm::vec3 halfExtents(World::PlayerHalfExtents);
        EXPECT_TRUE(TouchesPickup(floor, StandAt(4.0f, 1.0f, -2.0f), halfExtents));

        // The player is a meter wide too: they touch a little closer than a meter from middle to middle.
        EXPECT_TRUE(TouchesPickup(floor, StandAt(4.9f, 1.0f, -2.0f), halfExtents));
        EXPECT_FALSE(TouchesPickup(floor, StandAt(5.1f, 1.0f, -2.0f), halfExtents));
        EXPECT_FALSE(TouchesPickup(floor, StandAt(4.0f, 1.0f, -0.9f), halfExtents));
    }

    TEST(Pickups, AreNotTakenFromAnotherFloor)
    {
        const glm::vec3 floor(0.0f);
        const glm::vec3 halfExtents(World::PlayerHalfExtents);
        EXPECT_FALSE(TouchesPickup(floor, StandAt(0.0f, 3.0f, 0.0f), halfExtents));
        EXPECT_FALSE(TouchesPickup(floor, StandAt(0.0f, -3.0f, 0.0f), halfExtents));
    }

    TEST(Pickups, BobAboveTheFloor)
    {
        float lowest = CalculatePickupHeight(0.0f);
        float highest = lowest;
        for (float time = 0.0f; time < 10.0f; time += 0.05f)
        {
            lowest = std::min(lowest, CalculatePickupHeight(time));
            highest = std::max(highest, CalculatePickupHeight(time));
        }
        EXPECT_GT(lowest, 0.4f);
        EXPECT_LT(highest, 0.8f);
        EXPECT_GT(highest - lowest, 0.1f);
    }

    TEST(Pickups, AreLaidOutInFrontOfThePlayerApartFromEachOther)
    {
        const std::vector<World::PickupStart> starts = PlacePickupsInFront({1.0f, 2.0f, 3.0f}, 0.0f);
        ASSERT_EQ(starts.size(), GetPickupKinds().size());
        for (std::size_t index = 0; index < starts.size(); ++index)
        {
            // A yaw of 0 looks along -Z; the floor stays the floor of the player.
            EXPECT_FLOAT_EQ(starts[index].origin.y, 2.0f);
            EXPECT_LT(starts[index].origin.z, 3.0f);
            if (index > 0)
            {
                EXPECT_GT(glm::distance(starts[index].origin, starts[index - 1].origin), 1.0f);
            }
        }
    }
}
