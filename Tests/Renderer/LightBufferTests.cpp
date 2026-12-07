#include "Core/Scene/Transform.h"
#include "Renderer/Light.h"
#include "Renderer/LightBuffer.h"

#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace Abomination::Renderer
{
    namespace
    {
        constexpr float Tolerance = 1e-5f;
    }

    TEST(LightBuffer, LightsAreSeenFromTheCamera)
    {
        entt::registry registry;
        const entt::entity entity = registry.create();
        registry.emplace<Core::Transform>(entity, Core::Transform{.position = {1.0f, 2.0f, 3.0f}});
        registry.emplace<Light>(entity, Light{.color = {1.0f, 0.5f, 0.0f}, .intensity = 4.0f, .range = 6.0f});

        // A camera 10 m along +Z of the world: the light is 7 m in front of it (-Z), 1 m right, 2 m up.
        const glm::mat4 viewMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -10.0f));
        std::vector<ShaderLight> lights;
        GatherShaderLights(registry, viewMatrix, 1.0f, lights);

        ASSERT_EQ(lights.size(), 1u);
        EXPECT_EQ(lights[0].positionAndRange, glm::vec4(1.0f, 2.0f, -7.0f, 6.0f));

        // The color is multiplied by the intensity; a point light is type 0.
        EXPECT_EQ(lights[0].colorAndType, glm::vec4(4.0f, 2.0f, 0.0f, 0.0f));
    }

    TEST(LightBuffer, SpotCarriesItsDirectionAndTheCosinesOfItsCones)
    {
        entt::registry registry;
        const entt::entity entity = registry.create();

        // Turned 90 degrees around the vertical: its forward (-Z) becomes -X.
        registry.emplace<Core::Transform>(
            entity, Core::Transform{.rotation = glm::angleAxis(glm::radians(90.0f), Core::WorldUp)});
        registry.emplace<Light>(entity, Light{.type = LightType::Spot,
                                              .innerConeAngle = glm::radians(20.0f),
                                              .outerConeAngle = glm::radians(30.0f)});

        std::vector<ShaderLight> lights;
        GatherShaderLights(registry, glm::mat4(1.0f), 1.0f, lights);

        ASSERT_EQ(lights.size(), 1u);
        EXPECT_FLOAT_EQ(lights[0].colorAndType.w, 1.0f);
        EXPECT_NEAR(lights[0].directionAndOuterCosine.x, -1.0f, Tolerance);
        EXPECT_NEAR(lights[0].directionAndOuterCosine.w, std::cos(glm::radians(30.0f)), Tolerance);
        EXPECT_NEAR(lights[0].innerCosine.x, std::cos(glm::radians(20.0f)), Tolerance);
    }

    TEST(LightBuffer, DynamicLightsComeBeforeTheStaticOnes)
    {
        // Static, dynamic, static, dynamic, told apart by their range.
        entt::registry registry;
        for (int index = 0; index < 4; ++index)
        {
            const entt::entity entity = registry.create();
            registry.emplace<Core::Transform>(entity);
            registry.emplace<Light>(entity,
                                    Light{.range = static_cast<float>(index + 1), .isStatic = index % 2 == 0});
        }

        std::vector<ShaderLight> lights;
        const int dynamicCount = GatherShaderLights(registry, glm::mat4(1.0f), 1.0f, lights);

        // The two dynamic lights first, in the order they were found, then the two static ones.
        ASSERT_EQ(lights.size(), 4u);
        EXPECT_EQ(dynamicCount, 2);
        std::vector<float> ranges;
        for (const ShaderLight& light : lights)
            ranges.push_back(light.positionAndRange.w);
        const std::vector<float> dynamicRanges = {ranges[0], ranges[1]};
        const std::vector<float> staticRanges = {ranges[2], ranges[3]};
        EXPECT_TRUE(std::ranges::is_permutation(dynamicRanges, std::vector<float>{2.0f, 4.0f}));
        EXPECT_TRUE(std::ranges::is_permutation(staticRanges, std::vector<float>{1.0f, 3.0f}));
    }

    TEST(LightBuffer, OnlyTheLightOfTheShadowMapIsMarked)
    {
        // Two spots; the shadow map of the frame holds the shadows of the second.
        entt::registry registry;
        const entt::entity first = registry.create();
        registry.emplace<Core::Transform>(first);
        registry.emplace<Light>(first, Light{.type = LightType::Spot, .range = 1.0f});
        const entt::entity second = registry.create();
        registry.emplace<Core::Transform>(second);
        registry.emplace<Light>(second, Light{.type = LightType::Spot, .range = 2.0f, .castsShadows = true});

        std::vector<ShaderLight> lights;
        GatherShaderLights(registry, glm::mat4(1.0f), 1.0f, lights, second);

        ASSERT_EQ(lights.size(), 2u);
        for (const ShaderLight& light : lights)
            EXPECT_EQ(light.innerCosine.y, light.positionAndRange.w == 2.0f ? 1.0f : 0.0f);

        // Without a shadow map no light is marked.
        GatherShaderLights(registry, glm::mat4(1.0f), 1.0f, lights);
        for (const ShaderLight& light : lights)
            EXPECT_EQ(light.innerCosine.y, 0.0f);
    }
    TEST(LightBuffer, ModelIsGivenOnlyTheLightsThatReachIt)
    {
        // Three lights on the x axis, 2 m of range each, at 0, 5 and 10 m; a model of radius 1 at 6 m. Only the light at
        // 5 m reaches it: 1 m apart, less than 2 + 1. The others are 6 and 4 m away, more than 3.
        std::array<ShaderLight, 3> lights{};
        lights[0].positionAndRange = {0.0f, 0.0f, 0.0f, 2.0f};
        lights[1].positionAndRange = {5.0f, 0.0f, 0.0f, 2.0f};
        lights[2].positionAndRange = {10.0f, 0.0f, 0.0f, 2.0f};
        std::array<int, MaximumLampsPerModel> indices{};

        ASSERT_EQ(GatherLampsReaching(lights, {6.0f, 0.0f, 0.0f}, 1.0f, indices), 1);
        EXPECT_EQ(indices[0], 1);

        // A model of radius 2.5 reaches the light at 10 m as well: 4 m apart, less than 2 + 2.5.
        ASSERT_EQ(GatherLampsReaching(lights, {6.0f, 0.0f, 0.0f}, 2.5f, indices), 2);
        EXPECT_EQ(indices[0], 1);
        EXPECT_EQ(indices[1], 2);
    }

    TEST(LightBuffer, ModelReadsNoMoreLightsThanItsListHolds)
    {
        // Every light reaches the model; a list of two takes the first two, in the order of the buffer.
        std::array<ShaderLight, 3> lights{};
        for (ShaderLight& light : lights)
            light.positionAndRange = {0.0f, 0.0f, 0.0f, 5.0f};
        std::array<int, 2> indices{};

        ASSERT_EQ(GatherLampsReaching(lights, {0.0f, 0.0f, 0.0f}, 1.0f, indices), 2);
        EXPECT_EQ(indices[0], 0);
        EXPECT_EQ(indices[1], 1);
    }
}
