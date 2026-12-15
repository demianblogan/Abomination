#include "Application/BenchmarkRoute.h"

#include <gtest/gtest.h>

#include <glm/gtc/constants.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cmath>

namespace Abomination
{
    namespace
    {
        constexpr float Tick = 1.0f / 60.0f;

        // Walks a player along the route the way the game does: each tick the route says where to look and whether to
        // walk, and a walking player moves forward (along the yaw, see MouseLook.h) by speed meters per second. Returns
        // the number of ticks it took, at most maximumTicks.
        int Walk(BenchmarkRoute& route, glm::vec3& position, float speed, int maximumTicks)
        {
            int ticks = 0;
            while (!route.IsDone() && ticks < maximumTicks)
            {
                const RouteCommand command = route.Tick(position, Tick);
                if (command.isWalking)
                    position += glm::vec3(-std::sin(command.yaw), 0.0f, -std::cos(command.yaw)) * speed * Tick;
                ++ticks;
            }
            return ticks;
        }

        // Ticks until the route has warmed up.
        void WarmUp(BenchmarkRoute& route, const glm::vec3& position)
        {
            while (route.IsWarmingUp())
                EXPECT_FALSE(route.Tick(position, Tick).isWalking);
        }
    }

    TEST(BenchmarkRoute, StandsStillWhileWarmingUp)
    {
        // A stop 10 m ahead (map y 320 is game z -10, and yaw 0 looks along -Z).
        const std::array stops{RouteStop{"Ahead", 0, 320}};
        BenchmarkRoute route(stops, 0.0f);

        EXPECT_TRUE(route.IsWarmingUp());
        WarmUp(route, glm::vec3(0.0f));
        EXPECT_TRUE(route.Tick(glm::vec3(0.0f), Tick).isWalking);
    }

    TEST(BenchmarkRoute, WalksToEveryStopAndIsDone)
    {
        // 10 m north, then 10 m east: 20 m at 7 m/s, about 3 s after the warm-up.
        const std::array stops{RouteStop{"North", 0, 320}, RouteStop{"East", 320, 320}};
        BenchmarkRoute route(stops, 0.0f);
        glm::vec3 position(0.0f);
        WarmUp(route, position);

        EXPECT_EQ(route.GetSection(), "North");
        Walk(route, position, 7.0f, 10 * 60);

        EXPECT_TRUE(route.IsDone());
        EXPECT_FALSE(route.GetStuckStop().has_value());
        EXPECT_TRUE(route.GetSection().empty());
        // At the last stop (x 10 m, z -10 m), within the distance that counts as reached.
        EXPECT_NEAR(position.x, 10.0f, BenchmarkRoute::ReachedDistance);
        EXPECT_NEAR(position.z, -10.0f, BenchmarkRoute::ReachedDistance);
    }

    TEST(BenchmarkRoute, TurnsBeforeWalkingToAStopBehind)
    {
        // The stop is behind the player (map y -320 is game z +10): they turn first, then walk.
        const std::array stops{RouteStop{"Behind", 0, -320}};
        BenchmarkRoute route(stops, 0.0f);
        WarmUp(route, glm::vec3(0.0f));

        EXPECT_FALSE(route.Tick(glm::vec3(0.0f), Tick).isWalking);

        // Half a turn at TurnSpeed takes pi / TurnSpeed seconds; after it the player walks.
        RouteCommand command;
        for (int tick = 0; tick < static_cast<int>(glm::pi<float>() / BenchmarkRoute::TurnSpeed / Tick) + 2; ++tick)
            command = route.Tick(glm::vec3(0.0f), Tick);
        EXPECT_TRUE(command.isWalking);
        EXPECT_NEAR(std::abs(std::remainder(command.yaw, glm::two_pi<float>())), glm::pi<float>(), 0.01f);
    }

    TEST(BenchmarkRoute, LooksAroundOnceAtAStop)
    {
        // The player stands on the stop: it is reached at once, and they turn a full circle in 2 seconds, not walking.
        const std::array stops{RouteStop{"Here", 0, 0, 2.0f}};
        BenchmarkRoute route(stops, 0.0f);
        WarmUp(route, glm::vec3(0.0f));

        float startYaw = route.Tick(glm::vec3(0.0f), Tick).yaw;
        RouteCommand command;
        int ticks = 0;
        while (!route.IsDone())
        {
            command = route.Tick(glm::vec3(0.0f), Tick);
            EXPECT_FALSE(command.isWalking);
            ++ticks;
        }

        EXPECT_NEAR(ticks, 2 * 60, 2);
        EXPECT_NEAR(command.yaw - startYaw, glm::two_pi<float>(), 0.1f);
    }

    TEST(BenchmarkRoute, EndsWhenThePlayerIsStuck)
    {
        // The player never moves (a wall in the way): the route ends after StuckSeconds and says which stop it was.
        const std::array stops{RouteStop{"Open", 0, 0}, RouteStop{"Walled", 0, 320}};
        BenchmarkRoute route(stops, 0.0f);
        glm::vec3 position(0.0f);
        WarmUp(route, position);

        const int ticks = Walk(route, position, 0.0f, 10 * 60);

        EXPECT_TRUE(route.IsDone());
        ASSERT_TRUE(route.GetStuckStop().has_value());
        EXPECT_EQ(*route.GetStuckStop(), 1u);
        EXPECT_NEAR(ticks * Tick, BenchmarkRoute::StuckSeconds, 0.1f);
    }

    TEST(BenchmarkRoute, InterpolatesTheTurnBetweenTicks)
    {
        // Looking around a full circle in 1 s: a tick turns by 2 pi / 60; halfway between two ticks, by half of that.
        const std::array stops{RouteStop{"Here", 0, 0, 1.0f}};
        BenchmarkRoute route(stops, 0.0f);
        WarmUp(route, glm::vec3(0.0f));
        route.Tick(glm::vec3(0.0f), Tick);
        const float before = route.Tick(glm::vec3(0.0f), Tick).yaw;
        const float after = route.Tick(glm::vec3(0.0f), Tick).yaw;

        EXPECT_NEAR(route.Interpolate(0.5f).yaw, (before + after) / 2.0f, 1e-5f);
        EXPECT_NEAR(route.Interpolate(1.0f).yaw, after, 1e-5f);
    }

    TEST(BenchmarkRoute, TheChapelRouteHasStopsAndSections)
    {
        const auto stops = GetChapelRoute();
        ASSERT_FALSE(stops.empty());
        for (const RouteStop& stop : stops)
            EXPECT_FALSE(stop.section.empty());
    }

    TEST(RouteMeasurement, OnePercentLowShowsTheStutterTheAverageHides)
    {
        // 990 frames of 10 ms and 10 of 50 ms: 1000 frames in 10.4 s, about 96 FPS on average, but the slowest 1% (the
        // 10 frames of 50 ms) run at 20 FPS.
        RouteMeasurement measurement;
        for (int frame = 0; frame < 990; ++frame)
            measurement.AddFrame("Square", 0.010f, 8.0f);
        for (int frame = 0; frame < 10; ++frame)
            measurement.AddFrame("Square", 0.050f, 8.0f);

        const RouteMeasurement::Summary summary = measurement.Summarize();
        EXPECT_EQ(summary.frameCount, 1000);
        EXPECT_NEAR(summary.seconds, 10.4f, 1e-3f);
        EXPECT_NEAR(summary.averageFPS, 1000.0f / 10.4f, 0.01f);
        EXPECT_NEAR(summary.onePercentLowFPS, 20.0f, 0.01f);
        EXPECT_NEAR(summary.slowestFrameMilliseconds, 50.0f, 1e-3f);
        EXPECT_FLOAT_EQ(summary.GPUMilliseconds, 8.0f);
    }

    TEST(RouteMeasurement, KeepsSectionsInTheOrderReachedAndAddsAReturnToTheFirstVisit)
    {
        RouteMeasurement measurement;
        measurement.AddFrame("Courtyard", 0.020f, std::nullopt);
        measurement.AddFrame("Nave", 0.040f, 30.0f);
        measurement.AddFrame("Courtyard", 0.030f, std::nullopt);

        ASSERT_EQ(measurement.GetSections().size(), 2u);
        EXPECT_EQ(measurement.GetSections()[0], "Courtyard");
        EXPECT_EQ(measurement.GetSections()[1], "Nave");
        EXPECT_EQ(measurement.Summarize("Courtyard").frameCount, 2);
        EXPECT_NEAR(measurement.Summarize("Courtyard").averageFPS, 40.0f, 0.01f);
        // No GPU measurement came in for the courtyard; the nave has one.
        EXPECT_FLOAT_EQ(measurement.Summarize("Courtyard").GPUMilliseconds, 0.0f);
        EXPECT_FLOAT_EQ(measurement.Summarize("Nave").GPUMilliseconds, 30.0f);
        EXPECT_EQ(measurement.Summarize("Cellar").frameCount, 0);
    }

    TEST(RouteMeasurement, TheReportSaysWhereThePlayerGotStuck)
    {
        RouteMeasurement measurement;
        measurement.AddFrame("Nave", 0.020f, std::nullopt);

        EXPECT_NE(measurement.FormatReport("Nave").find("stuck"), std::string::npos);
        EXPECT_EQ(measurement.FormatReport("").find("stuck"), std::string::npos);
        EXPECT_NE(measurement.FormatReport("").find("Whole route"), std::string::npos);
    }
}
