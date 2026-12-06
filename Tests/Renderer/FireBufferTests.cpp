#include "Renderer/Fire.h"
#include "Renderer/FireBuffer.h"
#include "Renderer/Light.h"

#include <gtest/gtest.h>

#include <vector>

namespace Abomination::Renderer
{
    TEST(FireBuffer, FireBrighterThanItsSteadyLightAddsTheDifferenceInItsColor)
    {
        entt::registry registry;
        const entt::entity fire = registry.create();
        registry.emplace<Light>(fire, Light{.color = {1.0f, 0.5f, 0.25f}, .intensity = 6.0f});
        registry.emplace<Flicker>(fire, Flicker{.baseIntensity = 5.0f});

        std::vector<glm::vec4> flickers;
        const std::vector<entt::entity> fires = {fire};
        GatherFireFlickers(registry, fires, flickers);

        ASSERT_EQ(flickers.size(), 1u);
        EXPECT_EQ(flickers[0], glm::vec4(1.0f, 0.5f, 0.25f, 0.0f));
    }

    TEST(FireBuffer, FireDimmerThanItsSteadyLightTakesLightAway)
    {
        entt::registry registry;
        const entt::entity fire = registry.create();
        registry.emplace<Light>(fire, Light{.color = {1.0f, 1.0f, 1.0f}, .intensity = 4.0f});
        registry.emplace<Flicker>(fire, Flicker{.baseIntensity = 5.0f});

        std::vector<glm::vec4> flickers;
        const std::vector<entt::entity> fires = {fire};
        GatherFireFlickers(registry, fires, flickers);

        ASSERT_EQ(flickers.size(), 1u);
        EXPECT_EQ(flickers[0], glm::vec4(-1.0f, -1.0f, -1.0f, 0.0f));
    }

    TEST(FireBuffer, GoneFireKeepsItsPlaceAndAddsNothing)
    {
        entt::registry registry;
        const entt::entity gone = registry.create();
        const entt::entity fire = registry.create();
        registry.emplace<Light>(fire, Light{.color = {1.0f, 1.0f, 1.0f}, .intensity = 7.0f});
        registry.emplace<Flicker>(fire, Flicker{.baseIntensity = 5.0f});
        registry.destroy(gone);

        // The numbers of the fires stay: the second is still the second.
        std::vector<glm::vec4> flickers;
        const std::vector<entt::entity> fires = {gone, fire};
        GatherFireFlickers(registry, fires, flickers);

        ASSERT_EQ(flickers.size(), 2u);
        EXPECT_EQ(flickers[0], glm::vec4(0.0f));
        EXPECT_EQ(flickers[1], glm::vec4(2.0f, 2.0f, 2.0f, 0.0f));
    }
}
