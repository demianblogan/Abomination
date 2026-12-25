#include "Gameplay/Weapons/Axe.h"

#include "Gameplay/Characters/Health.h"
#include "Gameplay/Effects/Effects.h"
#include "Gameplay/Enemies/Corpses.h"
#include "Physics/CharacterBody.h"
#include "World/BrushGrid.h"

#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        // A box brush with its six sides as planes, straight from its corners.
        World::CollisionBrush CreateBoxBrush(const glm::dvec3& minimum, const glm::dvec3& maximum)
        {
            World::CollisionBrush brush;
            brush.bounds = {.minimum = minimum, .maximum = maximum};
            const std::array<glm::dvec3, 3> axes = {glm::dvec3(1, 0, 0), glm::dvec3(0, 1, 0), glm::dvec3(0, 0, 1)};
            for (const glm::dvec3& axis : axes)
            {
                brush.planes.push_back({.normal = axis, .distanceFromOrigin = glm::dot(axis, maximum)});
                brush.planes.push_back({.normal = -axis, .distanceFromOrigin = glm::dot(-axis, minimum)});
            }
            return brush;
        }

        // The player's eyes at the origin, looking along -Z (no turn), and a dog-sized box with 90 health.
        struct AxeWorld
        {
            entt::registry registry;
            entt::entity player = registry.create();
            Core::Transform eyes;
            Effects effects;

            entt::entity AddDog(const glm::vec3& position)
            {
                const entt::entity dog = registry.create();
                registry.emplace<Core::Transform>(dog, Core::Transform{.position = position});
                registry.emplace<Physics::CharacterBody>(dog, Physics::CharacterBody{.halfExtents = {0.3, 0.3, 0.5}});
                registry.emplace<Health>(dog, Health{.current = 90.0f, .maximum = 90.0f});
                return dog;
            }
        };
    }

    // Before a swing, at its start and after it the axe is where it is held; at the end of the wind-up it is at the
    // wind-up pose, during the hold at the end of the strike.
    TEST(Axe, SwingPassesThroughItsPoses)
    {
        const AxeSettings settings;
        const AxeSwingKeyframes& swing = settings.swings[0];

        EXPECT_EQ(CalculateAxeSwingPose(settings, 0, 0.0f).offset, glm::vec3(0.0f));
        EXPECT_EQ(CalculateAxeSwingPose(settings, 0, settings.windUpDuration).offset, swing.windUp.offset);
        const float hold = settings.windUpDuration + settings.strikeDuration + settings.holdDuration * 0.5f;
        EXPECT_EQ(CalculateAxeSwingPose(settings, 0, hold).rotation, swing.strike.rotation);
        EXPECT_EQ(CalculateAxeSwingPose(settings, 0, CalculateAxeSwingDuration(settings)).offset, glm::vec3(0.0f));
        EXPECT_EQ(CalculateAxeSwingPose(settings, 0, 1000.0f).rotation, glm::vec3(0.0f));
    }

    // A dog in front within reach is the target; one too far, behind or far to the side is not.
    TEST(Axe, FindsTheTargetInsideTheArc)
    {
        AxeWorld world;
        const AxeSettings settings;
        const entt::entity inFront = world.AddDog({0.0f, -0.3f, -1.2f});

        EXPECT_EQ(FindAxeTarget(world.registry, world.player, world.eyes, settings, {}).entity, inFront);

        world.registry.get<Core::Transform>(inFront).position = {0.0f, -0.3f, -3.0f};
        EXPECT_EQ(FindAxeTarget(world.registry, world.player, world.eyes, settings, {}).entity, entt::null) << "too far";

        world.registry.get<Core::Transform>(inFront).position = {0.0f, -0.3f, 1.5f};
        EXPECT_EQ(FindAxeTarget(world.registry, world.player, world.eyes, settings, {}).entity, entt::null) << "behind";

        world.registry.get<Core::Transform>(inFront).position = {1.4f, -0.3f, -0.3f};
        EXPECT_EQ(FindAxeTarget(world.registry, world.player, world.eyes, settings, {}).entity, entt::null) << "aside";
    }

    // Of two dogs inside the arc the nearer is hit.
    TEST(Axe, MeetsTheNearestPointInsideTheArc)
    {
        const AxeSettings settings;
        const Core::Transform eyes;
        const std::array<glm::vec3, 4> points{{
            {0.0f, 0.0f, -1.4f},
            {0.1f, 0.0f, -1.0f},
            // Nearer, but far aside; and straight below the feet.
            {0.8f, 0.0f, 0.0f},
            {0.0f, -0.7f, -0.1f},
        }};

        EXPECT_EQ(FindNearestInArc(points, eyes, settings), points[1]);
        EXPECT_FALSE(FindNearestInArc(std::span(points).subspan(2), eyes, settings).has_value());
    }

    TEST(Axe, HitsTheNearestTarget)
    {
        AxeWorld world;
        world.AddDog({0.3f, -0.3f, -1.5f});
        const entt::entity nearer = world.AddDog({-0.2f, -0.3f, -1.0f});

        EXPECT_EQ(FindAxeTarget(world.registry, world.player, world.eyes, AxeSettings{}, {}).entity, nearer);
    }

    // A press starts a swing; its blow lands halfway through the strike, once: two blows kill a dog with 90 health.
    TEST(Axe, TwoBlowsKillADog)
    {
        AxeWorld world;
        const entt::entity dog = world.AddDog({0.0f, -0.3f, -1.2f});
        Axe axe;
        constexpr float Tick = 1.0f / 60.0f;

        const AxeTickResult first = UpdateAxe(world.registry, world.player, axe, world.effects, world.eyes, {}, true, true,
                                              Tick);
        EXPECT_TRUE(first.hasStartedSwing);
        EXPECT_TRUE(axe.hasTargetInReach);
        EXPECT_EQ(world.registry.get<Health>(dog).current, 90.0f) << "no damage before the blow lands";

        int hurtCount = 0;
        bool hasKilled = false;
        for (int tick = 0; tick < 120; ++tick)
        {
            const AxeTickResult result =
                UpdateAxe(world.registry, world.player, axe, world.effects, world.eyes, {}, true, true, Tick);
            hurtCount += result.hasHurt ? 1 : 0;
            hasKilled = hasKilled || result.hasKilled;
        }
        EXPECT_GE(hurtCount, 2);
        EXPECT_TRUE(hasKilled);
        EXPECT_LE(world.registry.get<Health>(dog).current, 0.0f);
    }

    // A blow hits a wall in front within reach even where the middle of the screen does not point: the blade sweeps the
    // whole arc. A wall beyond reach, or behind, is not hit.
    TEST(Axe, HitsAWallAnywhereInTheArc)
    {
        const AxeSettings settings;
        const Core::Transform eyes;

        // A wall to the front left, out of the line of the view: x from -3 to -0.6, z from -1.2 to -1.0.
        const std::vector<World::CollisionBrush> aside = {CreateBoxBrush({-3.0, -2.0, -1.2}, {-0.6, 2.0, -1.0})};
        EXPECT_TRUE(FindAxeWall(eyes, settings, {.walls = aside}).has_value());

        const std::vector<World::CollisionBrush> far = {CreateBoxBrush({-3.0, -2.0, -3.2}, {3.0, 2.0, -3.0})};
        EXPECT_FALSE(FindAxeWall(eyes, settings, {.walls = far}).has_value());

        const std::vector<World::CollisionBrush> behind = {CreateBoxBrush({-3.0, -2.0, 1.0}, {3.0, 2.0, 1.2})};
        EXPECT_FALSE(FindAxeWall(eyes, settings, {.walls = behind}).has_value());
    }

    // Of walls in the arc, the one where the crosshair points is hit, even when another is nearer to the side.
    TEST(Axe, HitsTheWallUnderTheCrosshairFirst)
    {
        const std::vector<World::CollisionBrush> walls = {
            CreateBoxBrush({-3.0, -2.0, -1.5}, {3.0, 2.0, -1.4}),
            CreateBoxBrush({-3.0, -2.0, -1.2}, {-0.7, 2.0, -0.6}),
        };
        const std::optional<World::TraceResult> wall = FindAxeWall(Core::Transform{}, AxeSettings{}, {.walls = walls});
        ASSERT_TRUE(wall.has_value());
        EXPECT_NEAR(wall->endPosition.x, 0.0, 1e-3) << "straight ahead";
    }

    // A cut in wood fits the flat wood around the hit: whole in the middle of a beam, smaller near its edge, none
    // across its corner.
    TEST(Axe, FitsTheCutOnTheWood)
    {
        // A wooden board whose face looks +Z at z = 0, from -1 to 1 along x and y.
        World::CollisionBrush board = CreateBoxBrush({-1.0, -1.0, -0.2}, {1.0, 1.0, 0.0});
        board.planeSurfaces.assign(board.planes.size(), World::Surface::Wood);
        const std::vector<World::CollisionBrush> brushes = {board};
        const glm::vec3 normal(0.0f, 0.0f, 1.0f);
        const glm::vec3 along(1.0f, 0.0f, 0.0f);

        EXPECT_EQ(FitCut({.walls = brushes}, {0.0f, 0.0f, 0.0f}, normal, along, World::Surface::Wood, 0.16f), 1.0f);
        EXPECT_EQ(FitCut({.walls = brushes}, {0.9f, 0.0f, 0.0f}, normal, along, World::Surface::Wood, 0.16f), 0.5f) << "near the edge";
        EXPECT_EQ(FitCut({.walls = brushes}, {0.99f, 0.0f, 0.0f}, normal, along, World::Surface::Wood, 0.16f), 0.0f) << "at the edge";
    }

    // A body lying in front is hit, as the shotgun hits it (enough blows burst it); one sinking into the floor is not.
    TEST(Axe, HitsABodyButNotASinkingOne)
    {
        AxeWorld world;
        const entt::entity body = world.AddDog({0.0f, -0.3f, -1.2f});
        world.registry.get<Health>(body).current = 0.0f;
        world.registry.emplace<Corpse>(body);

        EXPECT_EQ(FindAxeTarget(world.registry, world.player, world.eyes, AxeSettings{}, {}).entity, body);

        world.registry.get<Corpse>(body).isSinking = true;
        EXPECT_EQ(FindAxeTarget(world.registry, world.player, world.eyes, AxeSettings{}, {}).entity, entt::null);
    }

    // The two swings come by turns, and not while the axe is not up.
    TEST(Axe, SwingsComeByTurnsAndOnlyWhenReady)
    {
        AxeWorld world;
        Axe axe;
        const float swing = CalculateAxeSwingDuration(axe.settings);

        EXPECT_FALSE(UpdateAxe(world.registry, world.player, axe, world.effects, world.eyes, {}, false, true, 0.01f)
                         .hasStartedSwing);
        EXPECT_TRUE(UpdateAxe(world.registry, world.player, axe, world.effects, world.eyes, {}, true, true, 0.01f)
                        .hasStartedSwing);
        const int first = axe.swingIndex;
        EXPECT_FALSE(UpdateAxe(world.registry, world.player, axe, world.effects, world.eyes, {}, true, true, swing * 0.5f)
                         .hasStartedSwing);
        EXPECT_TRUE(UpdateAxe(world.registry, world.player, axe, world.effects, world.eyes, {}, true, true, swing)
                        .hasStartedSwing);
        EXPECT_NE(axe.swingIndex, first);
    }
}
