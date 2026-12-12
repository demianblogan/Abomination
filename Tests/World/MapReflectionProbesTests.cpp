#include "World/MapReflectionProbes.h"

#include <gtest/gtest.h>

namespace Abomination::World
{
    namespace
    {
        MapEntity MakeEntity(std::unordered_map<std::string, std::string> properties)
        {
            return MapEntity{.properties = std::move(properties)};
        }

        constexpr float Tolerance = 1e-5f;
    }

    TEST(MapReflectionProbes, OtherEntitiesAreNoProbes)
    {
        EXPECT_FALSE(ReadMapReflectionProbe(MakeEntity({{"classname", "smoke"}, {"origin", "0 0 0"}})).has_value());
        EXPECT_FALSE(ReadMapReflectionProbe(MakeEntity({{"classname", "env_reflection"}})).has_value());
    }

    TEST(MapReflectionProbes, ProbeWithoutBoxIsTheOpenAir)
    {
        const auto probe = ReadMapReflectionProbe(MakeEntity({{"classname", "env_reflection"}, {"origin", "64 32 96"}}));
        ASSERT_TRUE(probe.has_value());

        // (x, y, z) of the map is (x, z, -y) / 32 in the game.
        EXPECT_NEAR(probe->position.x, 2.0f, Tolerance);
        EXPECT_NEAR(probe->position.y, 3.0f, Tolerance);
        EXPECT_NEAR(probe->position.z, -1.0f, Tolerance);
        EXPECT_FALSE(probe->boxMinimum.has_value());
    }

    TEST(MapReflectionProbes, BoxCornersAreSortedInTheGame)
    {
        // The corners in map units, the second one further along every axis of the map: the y of the map turns into -z,
        // so the corners swap there.
        const auto probe = ReadMapReflectionProbe(MakeEntity(
            {{"classname", "env_reflection"}, {"origin", "0 0 0"}, {"box", "-64 -128 0 64 128 96"}}));
        ASSERT_TRUE(probe.has_value());
        ASSERT_TRUE(probe->boxMinimum.has_value());
        EXPECT_NEAR(probe->boxMinimum->x, -2.0f, Tolerance);
        EXPECT_NEAR(probe->boxMinimum->y, 0.0f, Tolerance);
        EXPECT_NEAR(probe->boxMinimum->z, -4.0f, Tolerance);
        EXPECT_NEAR(probe->boxMaximum->x, 2.0f, Tolerance);
        EXPECT_NEAR(probe->boxMaximum->y, 3.0f, Tolerance);
        EXPECT_NEAR(probe->boxMaximum->z, 4.0f, Tolerance);
    }

    TEST(MapReflectionProbes, UnreadableBoxLeavesTheProbeWithoutOne)
    {
        const auto probe = ReadMapReflectionProbe(
            MakeEntity({{"classname", "env_reflection"}, {"origin", "0 0 0"}, {"box", "1 2 3"}}));
        ASSERT_TRUE(probe.has_value());
        EXPECT_FALSE(probe->boxMinimum.has_value());
    }
}
