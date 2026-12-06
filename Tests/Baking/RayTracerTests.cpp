#include "Baking/RayTracer.h"
#include "World/LevelMesh.h"
#include "World/MapParser.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace Abomination::Baking
{
    namespace
    {
        // A triangle in the plane z = 0 with corners (0, 0), (1, 0) and (0, 1).
        const Triangle Unit{.a = {0.0f, 0.0f, 0.0f}, .b = {1.0f, 0.0f, 0.0f}, .c = {0.0f, 1.0f, 0.0f}};

        // Random triangles in a box of 20 m, each up to 2 m across, the same every run.
        std::vector<Triangle> MakeRandomTriangles(int count, std::mt19937& random)
        {
            std::uniform_real_distribution<float> position(-10.0f, 10.0f), offset(-1.0f, 1.0f);
            std::vector<Triangle> triangles;
            for (int i = 0; i < count; ++i)
            {
                const glm::vec3 a(position(random), position(random), position(random));
                triangles.push_back(Triangle{
                    .a = a,
                    .b = a + glm::vec3(offset(random), offset(random), offset(random)),
                    .c = a + glm::vec3(offset(random), offset(random), offset(random)),
                    .id = static_cast<std::uint32_t>(i),
                });
            }
            return triangles;
        }

        // The answer without a tree: every triangle tested.
        std::optional<RayHit> IntersectAll(const std::vector<Triangle>& triangles, const glm::vec3& origin,
                                           const glm::vec3& direction, float maxDistance)
        {
            std::optional<RayHit> nearest;
            for (std::size_t i = 0; i < triangles.size(); ++i)
            {
                std::optional<RayHit> hit = IntersectTriangle(triangles[i], origin, direction);
                if (hit.has_value() && hit->distance < maxDistance &&
                    (!nearest.has_value() || hit->distance < nearest->distance))
                {
                    hit->triangle = triangles[i].id;
                    nearest = hit;
                }
            }
            return nearest;
        }
    }

    TEST(RayTracer, RayHitsTriangleStraightOn)
    {
        const std::optional<RayHit> hit = IntersectTriangle(Unit, {0.25f, 0.5f, 2.0f}, {0.0f, 0.0f, -1.0f});

        ASSERT_TRUE(hit.has_value());
        EXPECT_FLOAT_EQ(hit->distance, 2.0f);
        EXPECT_FLOAT_EQ(hit->u, 0.25f);
        EXPECT_FLOAT_EQ(hit->v, 0.5f);
    }

    TEST(RayTracer, RayMissesBesideBehindAndAlong)
    {
        EXPECT_FALSE(IntersectTriangle(Unit, {0.8f, 0.8f, 2.0f}, {0.0f, 0.0f, -1.0f}).has_value());  // outside
        EXPECT_FALSE(IntersectTriangle(Unit, {0.2f, 0.2f, 2.0f}, {0.0f, 0.0f, 1.0f}).has_value());   // pointing away
        EXPECT_FALSE(IntersectTriangle(Unit, {-1.0f, 0.2f, 0.0f}, {1.0f, 0.0f, 0.0f}).has_value());  // in its plane
    }

    TEST(RayTracer, TreeFindsWhatTestingEveryTriangleFinds)
    {
        std::mt19937 random(7);
        const std::vector<Triangle> triangles = MakeRandomTriangles(2000, random);
        const BoundingVolumeHierarchy tree(triangles);
        EXPECT_GT(tree.GetNodeCount(), 1u);

        std::uniform_real_distribution<float> position(-12.0f, 12.0f), axis(-1.0f, 1.0f), length(1.0f, 30.0f);
        for (int ray = 0; ray < 5000; ++ray)
        {
            const glm::vec3 origin(position(random), position(random), position(random));
            const glm::vec3 direction = glm::normalize(glm::vec3(axis(random), axis(random), axis(random)) + 1e-4f);
            const float maxDistance = length(random);

            const std::optional<RayHit> expected = IntersectAll(triangles, origin, direction, maxDistance);
            const std::optional<RayHit> found = tree.Intersect(origin, direction, maxDistance);
            ASSERT_EQ(found.has_value(), expected.has_value()) << "ray " << ray;
            EXPECT_EQ(tree.IsOccluded(origin, direction, maxDistance), expected.has_value()) << "ray " << ray;
            if (found.has_value())
            {
                EXPECT_NEAR(found->distance, expected->distance, 1e-4f) << "ray " << ray;
                EXPECT_EQ(tree.GetTriangles()[found->triangle].id, expected->triangle) << "ray " << ray;
            }
        }
    }

    TEST(RayTracer, ShadowCountsOnlyWhatIsBeforeTheLight)
    {
        // A wall 5 m away: a light 3 m away is not hidden by it, one 8 m away is.
        const BoundingVolumeHierarchy tree({Triangle{.a = {-10.0f, -10.0f, 5.0f}, .b = {10.0f, -10.0f, 5.0f},
                                                     .c = {0.0f, 10.0f, 5.0f}}});
        EXPECT_FALSE(tree.IsOccluded({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 3.0f));
        EXPECT_TRUE(tree.IsOccluded({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 8.0f));
    }

    TEST(RayTracer, EmptyTreeHidesNothing)
    {
        const BoundingVolumeHierarchy tree({});
        EXPECT_FALSE(tree.Intersect({0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 100.0f).has_value());
        EXPECT_FALSE(tree.IsOccluded({0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 100.0f));
    }

    // How many rays a second one thread traces through the chapel: run it on purpose, in Release
    // (AbominationTests --gtest_filter=*Benchmark* --gtest_also_run_disabled_tests).
    TEST(RayTracer, DISABLED_BenchmarkChapel)
    {
        const auto map = World::LoadMapFile(std::filesystem::path(ABOMINATION_TEST_ASSETS_DIRECTORY) / "Maps" / "Chapel.map");
        ASSERT_TRUE(map.has_value());
        const World::LevelMesh mesh =
            World::BuildLevelMesh(*World::GatherWorld(*map), [](const std::string&) { return glm::ivec2(64); });

        std::vector<Triangle> triangles;
        for (const World::LevelMeshPart& part : mesh.parts)
            for (std::size_t i = 0; i + 2 < part.data.indices.size(); i += 3)
                triangles.push_back(Triangle{.a = part.data.vertices[part.data.indices[i]].position,
                                             .b = part.data.vertices[part.data.indices[i + 1]].position,
                                             .c = part.data.vertices[part.data.indices[i + 2]].position});

        const auto buildStart = std::chrono::steady_clock::now();
        const BoundingVolumeHierarchy tree(triangles);
        const std::chrono::duration<double, std::milli> buildTime = std::chrono::steady_clock::now() - buildStart;

        // Rays from points inside the chapel in every direction, up to 20 m: like the rays of a bake. Made before the clock
        // starts, so only the tracing is measured.
        std::mt19937 random(3);
        std::uniform_real_distribution<float> x(1.0f, 23.0f), y(0.5f, 9.0f), z(-31.0f, -1.0f), axis(-1.0f, 1.0f);
        constexpr int RayCount = 2'000'000;
        std::vector<glm::vec3> origins, directions;
        for (int ray = 0; ray < RayCount; ++ray)
        {
            origins.emplace_back(x(random), y(random), z(random));
            directions.push_back(glm::normalize(glm::vec3(axis(random), axis(random), axis(random)) + 1e-4f));
        }
        int hits = 0;
        const auto traceStart = std::chrono::steady_clock::now();
        for (int ray = 0; ray < RayCount; ++ray)
            hits += tree.IsOccluded(origins[ray], directions[ray], 20.0f) ? 1 : 0;
        const std::chrono::duration<double> traceTime = std::chrono::steady_clock::now() - traceStart;

        std::cout << triangles.size() << " triangles, " << tree.GetNodeCount() << " nodes, built in " << buildTime.count()
                  << " ms; " << RayCount / traceTime.count() / 1e6 << " million rays a second on one thread, "
                  << 100 * hits / RayCount << "% hit something\n";
    }
}
