#include "Gameplay/Effects/FogWisps.h"
#include "Gameplay/Effects/Wind.h"
#include "World/CollisionBrush.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        constexpr float Reach = 2.0f;

        // A wide floor (its top at height 0), and a ceiling 5 m above it over everything east of x = 10.
        std::vector<World::CollisionBrush> MakeYardWithRoof()
        {
            return {World::CreateBoxCollisionBrush({0.0, -1.0, 0.0}, {100.0, 1.0, 100.0}),
                    World::CreateBoxCollisionBrush({55.0, 6.0, 0.0}, {45.0, 1.0, 100.0})};
        }
    }

    TEST(Wind, IsLevelAndOfLengthOne)
    {
        EXPECT_NEAR(glm::length(GetWindDirection()), 1.0f, 1e-5f);
        EXPECT_EQ(GetWindDirection().y, 0.0f);
    }

    TEST(Wind, GustsStayBetweenHalfAndOne)
    {
        for (int step = 0; step < 500; ++step)
        {
            const float gust = CalculateGust({step * 1.7f, 0.0f, step * -0.9f}, step * 0.31f);
            EXPECT_GE(gust, 0.5f);
            EXPECT_LE(gust, 1.0f);
        }
    }

    TEST(Wind, SkyIsNotSeenUnderARoofOrInsideAWall)
    {
        const std::vector<World::CollisionBrush> brushes = MakeYardWithRoof();
        EXPECT_TRUE(IsUnderSky(brushes, {0.0f, 1.0f, 0.0f}));
        EXPECT_FALSE(IsUnderSky(brushes, {20.0f, 1.0f, 0.0f}));
        EXPECT_FALSE(IsUnderSky(brushes, {0.0f, -0.5f, 0.0f}));
    }

    TEST(Wind, FaceOfTheSkyIsSkyNotARoof)
    {
        std::vector<World::CollisionBrush> brushes = MakeYardWithRoof();
        brushes[1].isSkyFace.assign(brushes[1].planes.size(), true);
        EXPECT_TRUE(IsUnderSky(brushes, {20.0f, 1.0f, 0.0f}));
    }

    TEST(FogWisps, StandOnTheGroundOrOnTheWaterOverIt)
    {
        const std::vector<World::CollisionBrush> walls = MakeYardWithRoof();
        const std::vector<World::CollisionBrush> water = {
            World::CreateBoxCollisionBrush({-50.0, 0.25, 0.0}, {10.0, 0.25, 10.0})};
        const WindGround ground{.walls = walls, .water = water};

        const std::optional<glm::vec3> onGround = FindWispPlace(ground, {0.0f, 1.0f, 0.0f}, Reach);
        ASSERT_TRUE(onGround.has_value());
        EXPECT_NEAR(onGround->y, 0.0f, 0.01f);

        const std::optional<glm::vec3> onWater = FindWispPlace(ground, {-50.0f, 1.0f, 0.0f}, Reach);
        ASSERT_TRUE(onWater.has_value());
        EXPECT_NEAR(onWater->y, 0.5f, 0.01f);
    }

    TEST(FogWisps, HaveNoPlaceUnderARoofNorCloseToAWall)
    {
        std::vector<World::CollisionBrush> walls = MakeYardWithRoof();
        walls.push_back(World::CreateBoxCollisionBrush({-20.0, 2.0, 0.0}, {0.5, 2.0, 10.0}));
        const WindGround ground{.walls = walls};

        EXPECT_FALSE(FindWispPlace(ground, {20.0f, 1.0f, 0.0f}, Reach).has_value());
        EXPECT_FALSE(FindWispPlace(ground, {-18.5f, 1.0f, 0.0f}, Reach).has_value());
        EXPECT_TRUE(FindWispPlace(ground, {-15.0f, 1.0f, 0.0f}, Reach).has_value());
    }

    TEST(FogWisps, FillThePlaceAtOnceAndNeverGetUnderTheRoof)
    {
        const std::vector<World::CollisionBrush> walls = MakeYardWithRoof();
        const WindGround ground{.walls = walls};
        const glm::vec3 eyes(0.0f, 1.7f, 0.0f);

        FogWisps fogWisps;
        UpdateFogWisps(fogWisps, ground, eyes, 0.0f, 1.0f / 60.0f);
        EXPECT_EQ(fogWisps.wisps.size(), static_cast<std::size_t>(fogWisps.settings.count));

        // Two minutes of wind towards the roof: whatever comes under it has faded out before.
        float windTime = 0.0f;
        for (int frame = 0; frame < 120 * 30; ++frame)
        {
            windTime += 1.0f / 30.0f;
            UpdateFogWisps(fogWisps, ground, eyes, windTime, 1.0f / 30.0f);
            for (const FogWisp& wisp : fogWisps.wisps)
            {
                if (wisp.foot.x > 10.0f)
                {
                    EXPECT_LT(wisp.presence, 0.1f);
                }
            }
        }
        EXPECT_GT(fogWisps.wisps.size(), 0u);
    }

    TEST(FogWisps, VolumesComeFarthestFirstAndNoneThatIsNotThere)
    {
        FogWisps fogWisps;
        fogWisps.wisps = {{.foot = {5.0f, 0.0f, 0.0f}, .presence = 1.0f},
                          {.foot = {15.0f, 0.0f, 0.0f}, .presence = 1.0f},
                          {.foot = {10.0f, 0.0f, 0.0f}, .presence = 0.0f}};
        std::vector<Renderer::FogWispVolume> volumes;
        CollectFogWispVolumes(fogWisps, {0.0f, 1.7f, 0.0f}, volumes);
        ASSERT_EQ(volumes.size(), 2u);
        EXPECT_EQ(volumes[0].footAndHeight.x, 15.0f);
        EXPECT_EQ(volumes[1].footAndHeight.x, 5.0f);
    }

    TEST(FogWisps, ClearedPlaceIsFilledAgainAtOnce)
    {
        const std::vector<World::CollisionBrush> walls = MakeYardWithRoof();
        const WindGround ground{.walls = walls};
        FogWisps fogWisps;
        UpdateFogWisps(fogWisps, ground, {0.0f, 1.7f, 0.0f}, 0.0f, 0.016f);
        ClearFogWisps(fogWisps);
        EXPECT_TRUE(fogWisps.wisps.empty());
        UpdateFogWisps(fogWisps, ground, {0.0f, 1.7f, 0.0f}, 0.0f, 0.016f);
        EXPECT_EQ(fogWisps.wisps.size(), static_cast<std::size_t>(fogWisps.settings.count));
    }
}
