#include "Gameplay/Effects/Flies.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <vector>

namespace Abomination::Gameplay
{
    TEST(Flies, OnlyRoundTheBodiesNearTheEyes)
    {
        const std::vector<glm::vec3> bodies = {{0.0f, 0.0f, 0.0f}, {5.0f, 0.0f, 0.0f}, {100.0f, 0.0f, 0.0f}};
        Flies flies;
        UpdateFlies(flies, bodies, glm::vec3(0.0f), 0.01f);
        ASSERT_EQ(flies.swarms.size(), 2u);
        EXPECT_EQ(flies.swarms[0].flies.size(), static_cast<std::size_t>(flies.settings.countPerBody));

        // Again: the same swarms. Far away: gone.
        UpdateFlies(flies, bodies, glm::vec3(0.0f), 0.01f);
        EXPECT_EQ(flies.swarms.size(), 2u);
        UpdateFlies(flies, bodies, glm::vec3(0.0f, 0.0f, 50.0f), 0.01f);
        EXPECT_TRUE(flies.swarms.empty());
    }

    TEST(Flies, KeepMovingOverTheBody)
    {
        const std::vector<glm::vec3> bodies = {{0.0f, 0.0f, 0.0f}};
        for (const float frame : {0.004f, 0.033f, 0.5f})
        {
            Flies flies;
            UpdateFlies(flies, bodies, glm::vec3(0.0f), frame);
            float flown = 0.0f;
            for (int index = 0; index < 1000; ++index)
            {
                const glm::vec3 before = flies.swarms[0].flies[0].offset;
                UpdateFlies(flies, bodies, glm::vec3(0.0f), frame);
                for (const Fly& fly : flies.swarms[0].flies)
                {
                    EXPECT_LT(glm::length(glm::vec2(fly.offset.x, fly.offset.z)), flies.settings.radius + 0.3f);
                    EXPECT_GT(fly.offset.y, flies.settings.lowest - 0.25f);
                    EXPECT_LT(fly.offset.y, flies.settings.highest + 0.25f);
                }
                flown += glm::distance(before, flies.swarms[0].flies[0].offset);
            }
            EXPECT_GT(flown, 1.0f) << frame;
        }
    }

    TEST(Flies, FaceTheCamera)
    {
        const std::vector<glm::vec3> bodies = {{0.0f, 0.0f, -3.0f}};
        Flies flies;
        for (int index = 0; index < 50; ++index)
            UpdateFlies(flies, bodies, glm::vec3(0.0f), 0.016f);

        // The camera of the identity looks along -z.
        Renderer::SpriteBatch batch;
        AddFlySprites(flies, glm::mat4(1.0f), batch);
        ASSERT_EQ(batch.GetSprites().size(), static_cast<std::size_t>(flies.settings.countPerBody));
        for (const Renderer::Sprite& sprite : batch.GetSprites())
        {
            EXPECT_NEAR(sprite.right.z, 0.0f, 1e-6f);
            EXPECT_NEAR(sprite.up.z, 0.0f, 1e-6f);
            EXPECT_NEAR(glm::dot(sprite.right, sprite.up), 0.0f, 1e-6f);
            EXPECT_NEAR(glm::length(sprite.up), flies.settings.halfSize, 1e-5f);
        }
    }
}
