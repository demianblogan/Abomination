#include "Gameplay/Effects/Effects.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>

namespace Abomination::Gameplay
{
    TEST(Effects, WallImpactThrowsParticlesAndLeavesMark)
    {
        Effects effects;
        const glm::vec3 point{1.0f, 2.0f, 3.0f};
        const glm::vec3 normal{0.0f, 0.0f, 1.0f};

        SpawnWallImpact(effects, point, normal);

        const auto expectedParticles = static_cast<std::size_t>(effects.settings.sparkCount + effects.settings.dustCount);
        EXPECT_EQ(effects.particles.GetCount(), expectedParticles);
        ASSERT_EQ(effects.decals.size(), 1u);

        // The mark lies a hair in front of the wall, not inside it.
        EXPECT_GT(glm::dot(effects.decals[0].position - point, normal), 0.0f);
    }

    // Only stone and iron spark: a pellet in wood knocks off chips instead, with the dust and the mark.
    TEST(Effects, WallImpactSparksOnlyOffStoneAndIron)
    {
        Effects effects;
        SpawnWallImpact(effects, glm::vec3(0.0f), glm::vec3(0.0f, 0.0f, 1.0f), World::Surface::Wood);

        const auto expectedParticles =
            static_cast<std::size_t>(effects.settings.pelletBitCount + effects.settings.dustCount);
        EXPECT_EQ(effects.particles.GetCount(), expectedParticles);
        EXPECT_EQ(effects.decals.size(), 1u);
    }

    // A pellet in water splashes and sends out a ring, and leaves no mark.
    TEST(Effects, PelletSplashesInWater)
    {
        Effects effects;
        SpawnWallImpact(effects, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), World::Surface::Water);

        EXPECT_GT(effects.particles.GetCount(), 0u);
        EXPECT_TRUE(effects.decals.empty());
        EXPECT_EQ(effects.ripples.size(), 1u);
    }

    TEST(Effects, PelletThrowsAJetOutOfTheWater)
    {
        Effects effects;
        SpawnWallImpact(effects, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), World::Surface::Water);

        // Its highest drop, over the first half second.
        float highest = 0.0f;
        for (int frame = 0; frame < 30; ++frame)
        {
            effects.particles.Update(1.0f / 60.0f, 25.0f);
            Renderer::SpriteBatch batch;
            effects.particles.AddSprites(batch);
            for (const Renderer::Sprite& sprite : batch.GetSprites())
                highest = std::max(highest, sprite.center.y);
        }
        EXPECT_GT(highest, 0.3f);
        EXPECT_LT(highest, 1.5f);
    }

    TEST(Effects, OldestMarksDisappearBeyondTheLimit)
    {
        Effects effects;
        effects.settings.maximumMarkCount = 4;

        for (int shot = 0; shot < 6; ++shot)
            SpawnWallImpact(effects, glm::vec3(static_cast<float>(shot), 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        ASSERT_EQ(effects.decals.size(), 4u);

        // Marks 0 and 1 are gone; the oldest one left is mark 2.
        EXPECT_NEAR(effects.decals.front().position.x, 2.0f, 1e-5f);
    }

    TEST(Effects, ClearRemovesEverything)
    {
        Effects effects;
        SpawnWallImpact(effects, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        SpawnBlood(effects.blood, {});

        ClearEffects(effects);

        EXPECT_EQ(effects.particles.GetCount(), 0u);
        EXPECT_TRUE(effects.decals.empty());
        EXPECT_TRUE(effects.blood.drops.empty());
    }
}
