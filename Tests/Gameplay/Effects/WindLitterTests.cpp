#include "Gameplay/Effects/WindLitter.h"
#include "World/CollisionBrush.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        // A wide floor (its top at height 0), and a ceiling 5 m above it over everything east of x = 6.
        std::vector<World::CollisionBrush> MakeYardWithRoof()
        {
            return {World::CreateBoxCollisionBrush({0.0, -1.0, 0.0}, {100.0, 1.0, 100.0}),
                    World::CreateBoxCollisionBrush({53.0, 6.0, 0.0}, {47.0, 1.0, 100.0})};
        }

        constexpr glm::vec3 Eyes{0.0f, 1.7f, 0.0f};
        constexpr float Step = 1.0f / 60.0f;
    }

    TEST(WindLitter, FillsThePlaceAtOnceLyingUnderTheSky)
    {
        const std::vector<World::CollisionBrush> walls = MakeYardWithRoof();
        WindLitter litter;
        UpdateWindLitter(litter, {.walls = walls}, Eyes, 0.0f, Step);
        EXPECT_EQ(litter.pieces.size(), static_cast<std::size_t>(litter.settings.count));
        for (const LitterPiece& piece : litter.pieces)
        {
            EXPECT_NEAR(piece.position.y, 0.0f, 0.05f);
            EXPECT_LE(piece.position.x, 6.0f);

            // Flat on the floor: the z axis of the picture points straight up.
            EXPECT_NEAR((piece.restRotation * glm::vec3(0.0f, 0.0f, 1.0f)).y, 1.0f, 1e-4f);
        }
    }

    TEST(WindLitter, GustsLiftPiecesWhichStayOutOfTheHouse)
    {
        const std::vector<World::CollisionBrush> walls = MakeYardWithRoof();
        WindLitter litter;
        std::ptrdiff_t mostFlying = 0;
        for (int frame = 0; frame < 60 * 60; ++frame)
        {
            UpdateWindLitter(litter, {.walls = walls}, Eyes, static_cast<float>(frame) * Step, Step);
            mostFlying = std::max(mostFlying, std::ranges::count(litter.pieces, true, &LitterPiece::isFlying));
            for (const LitterPiece& piece : litter.pieces)
            {
                // Never through the floor, and at most a hand under the roof.
                ASSERT_GT(piece.position.y, -0.01f);
                ASSERT_LT(piece.position.x, 6.5f);
            }
        }
        EXPECT_GT(mostFlying, 3);
        EXPECT_LT(mostFlying, litter.settings.count / 2);
    }

    TEST(WindLitter, LeavesFallFromTheTreesAndLieDown)
    {
        const std::vector<World::CollisionBrush> walls = MakeYardWithRoof();
        WindLitter litter;
        litter.settings.count = 0;
        litter.settings.liftRate = 0.0f;
        litter.settings.fallRate = 4.0f;
        litter.trees = {{-5.0f, 0.0f, 0.0f}};
        float highest = 0.0f;
        bool hasLanded = false;
        for (int frame = 0; frame < 60 * 15; ++frame)
        {
            UpdateWindLitter(litter, {.walls = walls}, Eyes, static_cast<float>(frame) * Step, Step);
            for (const LitterPiece& piece : litter.pieces)
            {
                highest = std::max(highest, piece.position.y);
                hasLanded |= !piece.isFlying;
                EXPECT_LT(piece.kind, WindLitter::LeafKindCount);
            }
        }
        EXPECT_GT(highest, 2.0f);
        EXPECT_TRUE(hasLanded);
    }

    TEST(WindLitter, SpritesTellWhereThePiecesWereTheFrameBefore)
    {
        WindLitter litter;
        litter.pieces = {{.position = {1.0f, 0.0f, 0.0f}, .halfSize = 0.1f, .presence = 1.0f}};

        // Drawn for the first time it has not moved.
        Renderer::SpriteBatch first;
        AddLitterSprites(litter, Eyes, first);
        ASSERT_EQ(first.GetSprites().size(), 1u);
        EXPECT_EQ(first.GetSprites()[0].blend, Renderer::SpriteBlend::Solid);
        EXPECT_EQ(first.GetSprites()[0].previousCenter, first.GetSprites()[0].center);

        litter.pieces[0].position.x = 1.5f;
        Renderer::SpriteBatch second;
        AddLitterSprites(litter, Eyes, second);
        EXPECT_FLOAT_EQ(second.GetSprites()[0].center.x, 1.5f);
        EXPECT_FLOAT_EQ(second.GetSprites()[0].previousCenter.x, 1.0f);

        // Standing still (the game paused) it has no motion left over.
        Renderer::SpriteBatch third;
        AddLitterSprites(litter, Eyes, third);
        EXPECT_EQ(third.GetSprites()[0].previousCenter, third.GetSprites()[0].center);
    }

    TEST(WindLitter, LiesOnTheWater)
    {
        const std::vector<World::CollisionBrush> walls = MakeYardWithRoof();
        const std::vector<World::CollisionBrush> water = {
            World::CreateBoxCollisionBrush({0.0, 0.25, 0.0}, {100.0, 0.25, 100.0})};
        WindLitter litter;
        UpdateWindLitter(litter, {.walls = walls, .water = water}, Eyes, 0.0f, Step);
        ASSERT_FALSE(litter.pieces.empty());
        for (const LitterPiece& piece : litter.pieces)
            EXPECT_NEAR(piece.position.y, 0.5f, 0.05f);
    }
}
