#include "Gameplay/Enemies/PackSteering.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <array>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        constexpr glm::vec3 HalfExtents{0.64f, 0.45f, 0.64f};
        constexpr glm::vec3 Forward{0.0f, 0.0f, -1.0f};
        constexpr float Speed = 8.5f;

        bool IsEverywhereFree(const glm::vec3&)
        {
            return true;
        }
    }

    TEST(PackSteering, AWayIsClearUntilSomeoneStandsOnIt)
    {
        const std::array others{PackMember{.position = {0.0f, 0.0f, -4.0f}}};

        EXPECT_FALSE(IsWayClear({0.0f, 0.0f, 0.0f}, Forward * 5.0f, others, HalfExtents));
        EXPECT_TRUE(IsWayClear({0.0f, 0.0f, 0.0f}, Forward * 2.0f, others, HalfExtents)) << "short of it";
        EXPECT_TRUE(IsWayClear({1.5f, 0.0f, 0.0f}, Forward * 5.0f, others, HalfExtents)) << "beside it";
        EXPECT_TRUE(IsWayClear({0.0f, 4.0f, 0.0f}, Forward * 5.0f, others, HalfExtents)) << "a floor above";
    }

    TEST(PackSteering, RunsStraightWithNobodyInTheWay)
    {
        float side = 1.0f;

        EXPECT_EQ(SteerAroundPack({}, Forward, Speed, {}, HalfExtents, side, IsEverywhereFree), Forward);
    }

    TEST(PackSteering, RunsBehindOneAsFast)
    {
        const std::array others{PackMember{.position = {0.0f, 0.0f, -1.4f}, .velocity = Forward * Speed}};
        float side = 1.0f;

        EXPECT_EQ(SteerAroundPack({}, Forward, Speed, others, HalfExtents, side, IsEverywhereFree), Forward);
    }

    TEST(PackSteering, GoesAroundOneThatStands)
    {
        const std::array others{PackMember{.position = {0.0f, 0.0f, -1.4f}}};
        float side = 1.0f;

        const std::optional<glm::vec3> way = SteerAroundPack({}, Forward, Speed, others, HalfExtents, side, IsEverywhereFree);

        ASSERT_TRUE(way.has_value());
        EXPECT_NEAR(glm::length(*way), 1.0f, 1e-4f);
        EXPECT_GT(std::abs(way->x), 0.4f);
        EXPECT_TRUE(IsWayClear({}, *way * Speed * 0.2f, others, HalfExtents));
    }

    TEST(PackSteering, TakesTheOtherSideOfAWallAndRemembersIt)
    {
        const std::array others{PackMember{.position = {0.0f, 0.0f, -1.4f}}};
        const auto isFree = [](const glm::vec3& way) { return way.x > 0.0f; };
        for (const float firstSide : {0.0f, 1.0f, -1.0f})
        {
            float side = firstSide;

            const std::optional<glm::vec3> way = SteerAroundPack({}, Forward, Speed, others, HalfExtents, side, isFree);

            ASSERT_TRUE(way.has_value());
            EXPECT_GT(way->x, 0.0f);
            EXPECT_EQ(side, -1.0f) << "to the right, whichever side was tried first";
        }
    }

    TEST(PackSteering, WaitsWhenEverySideIsTaken)
    {
        const std::array others{PackMember{.position = {0.0f, 0.0f, -1.4f}}};
        float side = 1.0f;

        EXPECT_FALSE(SteerAroundPack({}, Forward, Speed, others, HalfExtents, side,
                                     [](const glm::vec3&) { return false; }).has_value());
    }

    // Five in a row behind each other, one place to go to: they end around it, not in a queue. Four boxes fit around it; the
    // fifth runs around them near by, looking for a gap.
    TEST(PackSteering, APackSpreadsAroundItsPrey)
    {
        constexpr float Tick = 1.0f / 60.0f;
        std::vector<PackMember> pack;
        std::vector<float> sides(5, 0.0f);
        for (int index = 0; index < 5; ++index)
            pack.push_back({.position = {0.0f, 0.0f, 4.0f + 1.5f * static_cast<float>(index)}});

        for (int tick = 0; tick < 300; ++tick)
            for (std::size_t index = 0; index < pack.size(); ++index)
            {
                std::vector<PackMember> others = pack;
                others.erase(others.begin() + static_cast<std::ptrdiff_t>(index));
                PackMember& member = pack[index];
                member.velocity = {};
                if (glm::length(member.position) <= 1.5f)
                    continue;
                const std::optional<glm::vec3> way = SteerAroundPack(member.position, glm::normalize(-member.position), Speed,
                                                                     others, HalfExtents, sides[index], IsEverywhereFree);
                if (way.has_value() && IsWayClear(member.position, *way * Speed * Tick, others, HalfExtents))
                {
                    member.velocity = *way * Speed;
                    member.position += member.velocity * Tick;
                }
            }

        int nextToPrey = 0;
        for (const PackMember& member : pack)
        {
            nextToPrey += glm::length(member.position) < 2.0f ? 1 : 0;
            EXPECT_LT(glm::length(member.position), 4.0f);
        }
        EXPECT_GE(nextToPrey, 4);
    }
}
