#include "Gameplay/Effects/Blood.h"

#include "World/CollisionBrush.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        // A floor whose top is at height 0, 20 m wide.
        std::vector<World::CollisionBrush> MakeFloor()
        {
            return {World::CreateBoxCollisionBrush({0.0, -0.5, 0.0}, {10.0, 0.5, 10.0})};
        }

        // Shot along -z: the skin faces the shooter at z = 0, the pellet comes out at z = -0.4.
        const Wound TestWound{.entry = {0.0f, 0.6f, 0.0f},
                              .normal = {0.0f, 0.0f, 1.0f},
                              .exit = {0.0f, 0.6f, -0.4f},
                              .direction = {0.0f, 0.0f, -1.0f}};
    }

    TEST(Blood, FliesBackFromTheWoundAndOnBehindTheBody)
    {
        Blood blood;
        blood.settings.dropCount = 300;
        SpawnBlood(blood, TestWound);
        ASSERT_EQ(blood.drops.size(), 300u);

        int backCount = 0;
        for (const BloodDrop& drop : blood.drops)
        {
            const bool isBack = drop.position == TestWound.entry;
            backCount += isBack ? 1 : 0;
            EXPECT_GT(drop.velocity.z * (isBack ? 1.0f : -1.0f), 0.0f);
        }
        EXPECT_NEAR(static_cast<float>(backCount) / 300.0f, TestWound.backPart, 0.12f);
    }

    TEST(Blood, DropsStainTheFloorAndAreGone)
    {
        const std::vector<World::CollisionBrush> floor = MakeFloor();
        Blood blood;
        blood.settings.stainChance = 1.0f;
        SpawnBlood(blood, TestWound);
        for (int frame = 0; frame < 240; ++frame)
            UpdateBlood(blood, {.walls = floor}, 1.0f / 60.0f);

        EXPECT_TRUE(blood.drops.empty());
        EXPECT_EQ(blood.stains.size(), static_cast<std::size_t>(blood.settings.dropCount));
        for (const BloodStain& stain : blood.stains)
        {
            EXPECT_GT(stain.position.y, 0.0f) << "over the floor, not in it";
            EXPECT_LT(stain.position.y, 0.02f);
            EXPECT_NEAR(stain.right.y, 0.0f, 1e-4f) << "flat on it";
        }
    }

    TEST(Blood, WaterTakesTheDropsInWithoutAStain)
    {
        std::vector<World::CollisionBrush> water = MakeFloor();
        water[0].planeSurfaces.assign(water[0].planes.size(), World::Surface::Water);
        Blood blood;
        blood.settings.stainChance = 1.0f;
        SpawnBlood(blood, TestWound);
        for (int frame = 0; frame < 240; ++frame)
            UpdateBlood(blood, {.water = water}, 1.0f / 60.0f);

        EXPECT_TRUE(blood.drops.empty());
        EXPECT_TRUE(blood.stains.empty());
    }

    TEST(Blood, OldestStainsGoBeyondTheLimit)
    {
        const std::vector<World::CollisionBrush> floor = MakeFloor();
        Blood blood;
        blood.settings.stainChance = 1.0f;
        blood.settings.maximumStainCount = 5;
        SpawnBlood(blood, TestWound);
        for (int frame = 0; frame < 240; ++frame)
            UpdateBlood(blood, {.walls = floor}, 1.0f / 60.0f);
        EXPECT_EQ(blood.stains.size(), 5u);

        ClearBlood(blood);
        EXPECT_TRUE(blood.stains.empty());
    }

    TEST(Blood, NoneWhenTurnedOff)
    {
        Blood blood;
        blood.settings.dropCount = 0;
        SpawnBlood(blood, TestWound);
        EXPECT_TRUE(blood.drops.empty());
    }
}
