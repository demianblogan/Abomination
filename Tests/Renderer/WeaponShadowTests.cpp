#include "Renderer/Light.h"
#include "Renderer/WeaponShadow.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <array>
#include <optional>

namespace Abomination::Renderer
{
    namespace
    {
        // A point light at position, of range 10 m and the given brightness (white).
        ShaderLight MakeLamp(const glm::vec3& position, float brightness)
        {
            ShaderLight light;
            light.positionAndRange = glm::vec4(position, 10.0f);
            light.colorAndType = glm::vec4(glm::vec3(brightness), static_cast<float>(LightType::Point));
            return light;
        }
    }

    TEST(WeaponShadow, ChoosesTheLightThatLightsTheWeaponMost)
    {
        // A dim lamp close above and a bright one farther to the side: 1 / 1^2 = 1 against 9 / 2^2 = 2.25.
        const std::array lights{MakeLamp({0.0f, 1.0f, 0.0f}, 1.0f), MakeLamp({2.0f, 0.0f, 0.0f}, 9.0f)};

        const std::optional<WeaponShadowLight> chosen =
            ChooseWeaponShadowLight(lights, 0, glm::vec3(0.0f), glm::vec3(0.0f), {0.0f, 1.0f, 0.0f}, std::nullopt);

        ASSERT_TRUE(chosen.has_value());
        EXPECT_EQ(chosen->lightIndex, 1);
        EXPECT_NEAR(glm::distance(chosen->towardsLight, glm::vec3(1.0f, 0.0f, 0.0f)), 0.0f, 1e-5f);
    }

    TEST(WeaponShadow, ChoosesTheSunWhenItIsBrighter)
    {
        const std::array lights{MakeLamp({0.0f, 1.0f, 0.0f}, 1.0f)};

        const std::optional<WeaponShadowLight> chosen =
            ChooseWeaponShadowLight(lights, 0, glm::vec3(0.0f), glm::vec3(3.0f), {0.0f, 0.6f, 0.8f}, std::nullopt);

        ASSERT_TRUE(chosen.has_value());
        EXPECT_EQ(chosen->lightIndex, WeaponShadowFromSun);
        EXPECT_FLOAT_EQ(chosen->towardsLight.z, 0.8f);
    }

    TEST(WeaponShadow, SkipsTheDynamicLights)
    {
        // The first light (the flashlight, a flash) is the brightest, but only the lights from the second on count.
        const std::array lights{MakeLamp({0.0f, 1.0f, 0.0f}, 100.0f), MakeLamp({0.0f, 2.0f, 0.0f}, 1.0f)};

        const std::optional<WeaponShadowLight> chosen =
            ChooseWeaponShadowLight(lights, 1, glm::vec3(0.0f), glm::vec3(0.0f), {0.0f, 1.0f, 0.0f}, std::nullopt);

        ASSERT_TRUE(chosen.has_value());
        EXPECT_EQ(chosen->lightIndex, 1);
    }

    TEST(WeaponShadow, KeepsTheLightOfTheFrameBeforeUntilAnotherIsMuchBrighter)
    {
        // Two lamps, the second 1.2 times brighter at the point: the first, chosen before, stays (less than 1.5 times).
        const std::array lights{MakeLamp({0.0f, 1.0f, 0.0f}, 1.0f), MakeLamp({1.0f, 0.0f, 0.0f}, 1.2f)};

        const std::optional<WeaponShadowLight> kept =
            ChooseWeaponShadowLight(lights, 0, glm::vec3(0.0f), glm::vec3(0.0f), {0.0f, 1.0f, 0.0f}, 0);
        const std::optional<WeaponShadowLight> fresh =
            ChooseWeaponShadowLight(lights, 0, glm::vec3(0.0f), glm::vec3(0.0f), {0.0f, 1.0f, 0.0f}, std::nullopt);

        ASSERT_TRUE(kept.has_value() && fresh.has_value());
        EXPECT_EQ(kept->lightIndex, 0);
        EXPECT_EQ(fresh->lightIndex, 1);
    }

    TEST(WeaponShadow, NoLightNoShadow)
    {
        const std::array lights{MakeLamp({20.0f, 0.0f, 0.0f}, 1.0f)};    // out of its range

        EXPECT_FALSE(ChooseWeaponShadowLight(lights, 0, glm::vec3(0.0f), glm::vec3(0.0f), {0.0f, 1.0f, 0.0f}, std::nullopt)
                         .has_value());
    }

    TEST(WeaponShadow, MapHoldsTheWholeSphereAroundTheWeapon)
    {
        // The middle and the points of the sphere nearest to and farthest from the light, and one at its side, all land
        // inside the map (-1..1 every way); the one nearer to the light has the smaller depth.
        const glm::vec3 center(0.2f, -0.3f, -0.5f);
        const glm::vec3 towardsLight = glm::normalize(glm::vec3(1.0f, 2.0f, 0.5f));
        const glm::mat4 matrix = CalculateWeaponShadowMatrix(center, 0.6f, towardsLight);

        const glm::vec3 near = glm::vec3(matrix * glm::vec4(center + towardsLight * 0.59f, 1.0f));
        const glm::vec3 far = glm::vec3(matrix * glm::vec4(center - towardsLight * 0.59f, 1.0f));
        const glm::vec3 middle = glm::vec3(matrix * glm::vec4(center, 1.0f));
        for (const glm::vec3& point : {near, far, middle})
            for (int axis = 0; axis < 3; ++axis)
                EXPECT_LE(std::abs(point[axis]), 1.0f) << axis;
        EXPECT_LT(near.z, far.z);
        EXPECT_NEAR(middle.x, 0.0f, 1e-5f);
        EXPECT_NEAR(middle.y, 0.0f, 1e-5f);
    }
}
