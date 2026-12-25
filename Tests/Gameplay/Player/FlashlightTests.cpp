#include "Gameplay/GameplayState.h"
#include "Gameplay/Player/Flashlight.h"
#include "Renderer/Light.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace Abomination::Gameplay
{
    namespace
    {
        // The angle between two rotations (radians).
        float AngleBetween(const glm::quat& first, const glm::quat& second)
        {
            return glm::angle(glm::inverse(first) * second);
        }
    }

    TEST(Flashlight, TurnedOnItShinesAsASpotThatThrowsShadowsBesideTheEyes)
    {
        entt::registry registry;
        GameplayState state;
        state.flashlight.isFound = true;
        const Core::Transform eyes{.position = {0.0f, 1.6f, 0.0f}};

        ToggleFlashlight(state);
        UpdateFlashlight(state, registry, eyes, 0.016f);

        ASSERT_TRUE(registry.valid(state.flashlight.entity));
        const auto* light = registry.try_get<Renderer::Light>(state.flashlight.entity);
        ASSERT_NE(light, nullptr);
        EXPECT_EQ(light->type, Renderer::LightType::Spot);
        EXPECT_TRUE(light->castsShadows);
        EXPECT_FALSE(light->isStatic);
        EXPECT_EQ(registry.get<Core::Transform>(state.flashlight.entity).position,
                  eyes.position + state.flashlight.settings.offset);
    }

    TEST(Flashlight, DoesNothingUntilItIsFound)
    {
        GameplayState state;
        EXPECT_FALSE(ToggleFlashlight(state));
        EXPECT_FALSE(state.flashlight.isOn);

        FindFlashlight(state.flashlight);
        EXPECT_FALSE(state.flashlight.isOn);
        EXPECT_TRUE(ToggleFlashlight(state));
        EXPECT_TRUE(state.flashlight.isOn);
    }

    TEST(Flashlight, FoundItIsToldOf)
    {
        GameplayState state;
        EXPECT_FLOAT_EQ(CalculateHintOpacity(state.flashlight.hint), 0.0f);
        FindFlashlight(state.flashlight);
        UpdateHint(state.flashlight.hint, 1.0f);
        EXPECT_FLOAT_EQ(CalculateHintOpacity(state.flashlight.hint), 1.0f);
    }

    TEST(Flashlight, PutOutIsKeptButForgottenInANewCampaign)
    {
        entt::registry registry;
        GameplayState state;
        state.flashlight.isFound = true;
        ToggleFlashlight(state);
        UpdateFlashlight(state, registry, Core::Transform{}, 0.016f);

        // A restart of the level.
        PutOutFlashlight(state, registry);
        EXPECT_FALSE(state.flashlight.isOn);
        EXPECT_FALSE(registry.all_of<Renderer::Light>(state.flashlight.entity));
        EXPECT_TRUE(state.flashlight.isFound);

        ForgetFlashlight(state, registry);
        EXPECT_FALSE(state.flashlight.isFound);
    }

    TEST(Flashlight, TurnedOffItHasNoLight)
    {
        entt::registry registry;
        GameplayState state;
        state.flashlight.isFound = true;

        ToggleFlashlight(state);
        UpdateFlashlight(state, registry, Core::Transform{}, 0.016f);
        ToggleFlashlight(state);
        UpdateFlashlight(state, registry, Core::Transform{}, 0.016f);

        EXPECT_FALSE(registry.all_of<Renderer::Light>(state.flashlight.entity));
    }

    TEST(Flashlight, TurnedOnItPointsWhereTheViewLooksAtOnce)
    {
        entt::registry registry;
        GameplayState state;
        state.flashlight.isFound = true;
        const glm::quat turned = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        ToggleFlashlight(state);
        UpdateFlashlight(state, registry, Core::Transform{.rotation = turned}, 0.016f);

        EXPECT_NEAR(AngleBetween(registry.get<Core::Transform>(state.flashlight.entity).rotation, turned), 0.0f, 1e-3f);
    }

    TEST(Flashlight, BeamLagsBehindATurnOfTheView)
    {
        // A turn of 90 degrees: after one frame of 16 ms the beam has covered 1 - e^(-12 * 0.016) = 17% of it; after a
        // second, all of it but a trace.
        const glm::quat start(1.0f, 0.0f, 0.0f, 0.0f);
        const glm::quat target = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        const glm::quat afterFrame = FollowView(start, target, 12.0f, 0.016f);
        const float covered = 1.0f - std::exp(-12.0f * 0.016f);
        EXPECT_NEAR(AngleBetween(start, afterFrame), glm::radians(90.0f) * covered, 1e-3f);

        glm::quat aim = start;
        for (int frame = 0; frame < 60; ++frame)
            aim = FollowView(aim, target, 12.0f, 1.0f / 60.0f);
        EXPECT_LT(AngleBetween(aim, target), glm::radians(0.1f));
    }

    TEST(Flashlight, LagDoesNotDependOnTheFrameRate)
    {
        const glm::quat start(1.0f, 0.0f, 0.0f, 0.0f);
        const glm::quat target = glm::angleAxis(glm::radians(60.0f), glm::vec3(1.0f, 0.0f, 0.0f));

        const glm::quat oneFrame = FollowView(start, target, 12.0f, 0.032f);
        const glm::quat twoFrames = FollowView(FollowView(start, target, 12.0f, 0.016f), target, 12.0f, 0.016f);

        EXPECT_NEAR(AngleBetween(oneFrame, twoFrames), 0.0f, 1e-3f);
    }
}
