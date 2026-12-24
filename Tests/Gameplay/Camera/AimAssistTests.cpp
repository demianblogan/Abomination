#include "Gameplay/Camera/AimAssist.h"

#include "Core/Scene/Transform.h"
#include "Gameplay/Characters/Health.h"
#include "Gameplay/GameplayState.h"
#include "Gameplay/Player/Player.h"
#include "Physics/CharacterBody.h"

#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    namespace
    {
        constexpr float FrameTime = 0.01f;
        constexpr glm::vec2 StickTurn(0.01f, 0.0f);

        // The player at the middle looking along -Z, and an enemy as big as a dog ten meters ahead of their eyes, in a world
        // without walls.
        class AimAssistTest : public testing::Test
        {
        protected:
            AimAssistTest()
            {
                state.player = registry.create();
                registry.emplace<Core::Transform>(state.player);
                registry.emplace<LookAngles>(state.player);
                enemy = registry.create();
                registry.emplace<Core::Transform>(enemy).position = glm::vec3(0.0f, PlayerEyeHeight, -10.0f);
                registry.emplace<Physics::CharacterBody>(enemy).halfExtents = glm::dvec3(0.5, 0.4, 0.5);
                registry.emplace<Health>(enemy);
                state.monsters.push_back(enemy);
            }

            glm::vec2 Update(glm::vec2 stickTurn, bool isSteering)
            {
                return UpdateAimAssist(state, registry, stickTurn, isSteering, 1.0f, FrameTime);
            }

            // Long enough for the help to come fully.
            void Settle()
            {
                for (int frame = 0; frame < 50; ++frame)
                    static_cast<void>(Update({0.0f, 0.0f}, false));
            }

            entt::registry registry;
            GameplayState state;
            entt::entity enemy = entt::null;
        };
    }

    TEST(AimAssist, AnglesPointAtThePoint)
    {
        const glm::vec3 point(3.0f, 2.0f, -4.0f);
        const glm::vec3 direction =
            CalculateCameraRotation(CalculateAimAngles(glm::vec3(0.0f), point)) * Core::LocalForward;
        const glm::vec3 expected = glm::normalize(point);
        EXPECT_NEAR(direction.x, expected.x, 1e-5f);
        EXPECT_NEAR(direction.y, expected.y, 1e-5f);
        EXPECT_NEAR(direction.z, expected.z, 1e-5f);
    }

    TEST(AimAssist, TurnGoesTheShorterWayRound)
    {
        const glm::vec2 turn = CalculateTurn({.yaw = glm::radians(359.0f)}, {.yaw = glm::radians(1.0f)});
        EXPECT_NEAR(turn.x, glm::radians(-2.0f), 1e-5f) << "two degrees to the left";
    }

    TEST(AimAssist, StrengthFallsBesideTheBody)
    {
        const AimAssistSettings settings;
        const glm::vec3 center(0.0f, 0.0f, -10.0f);
        const glm::vec3 halfExtents(0.5f, 0.4f, 0.5f);
        const auto calculate = [&](float yawDegrees)
        {
            return CalculateAimStrength(settings, {.yaw = glm::radians(yawDegrees)}, glm::vec3(0.0f), center, halfExtents);
        };
        EXPECT_EQ(calculate(2.0f), 1.0f) << "half of the body is 2.9 degrees wide";
        EXPECT_GT(calculate(4.0f), 0.0f);
        EXPECT_LT(calculate(4.0f), 1.0f);
        EXPECT_EQ(calculate(8.0f), 0.0f);
        EXPECT_EQ(calculate(180.0f), 0.0f);
    }

    TEST_F(AimAssistTest, SlowsTheStickOnAnEnemy)
    {
        Settle();
        EXPECT_NEAR(Update(StickTurn, true).x, StickTurn.x * (1.0f - state.aimAssist.settings.slowdown), 1e-6f);
    }

    TEST_F(AimAssistTest, FollowsAPartOfTheWayOnlyWhileSteering)
    {
        Settle();
        auto& position = registry.get<Core::Transform>(enemy).position;
        position.x += 0.05f;
        EXPECT_EQ(Update({0.0f, 0.0f}, false).x, 0.0f) << "the sticks at rest: the view stays";

        position.x += 0.05f;
        const float moved = 0.05f / 10.0f;
        EXPECT_NEAR(Update({0.0f, 0.0f}, true).x, moved * state.aimAssist.settings.follow, 1e-5f);
    }

    TEST_F(AimAssistTest, NeverWhirlsTheViewRound)
    {
        Settle();
        registry.get<Core::Transform>(enemy).position.x += 0.4f;
        state.aimAssist.settings.follow = 1.0f;
        EXPECT_LE(Update({0.0f, 0.0f}, true).x, state.aimAssist.settings.maximumFollowSpeed * FrameTime + 1e-6f);
    }

    TEST_F(AimAssistTest, NoHelpWithTheDeadTheFarOrWhenSwitchedOff)
    {
        registry.get<Health>(enemy).current = 0.0f;
        Settle();
        EXPECT_EQ(Update(StickTurn, true), StickTurn);

        registry.get<Health>(enemy).current = 50.0f;
        registry.get<Core::Transform>(enemy).position.z = -100.0f;
        Settle();
        EXPECT_EQ(Update(StickTurn, true), StickTurn);

        registry.get<Core::Transform>(enemy).position.z = -10.0f;
        state.aimAssist.settings.isEnabled = false;
        Settle();
        EXPECT_EQ(Update(StickTurn, true), StickTurn);
    }
}
