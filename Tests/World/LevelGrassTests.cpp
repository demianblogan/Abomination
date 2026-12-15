#include "World/LevelGrass.h"

#include "World/MapCoordinates.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Abomination::World
{
    namespace
    {
        // Every tuft has three quads of four vertices.
        constexpr std::size_t VerticesPerTuft = 12;

        // The ground that grows the most grass: 5 tufts a square meter.
        constexpr const char* DeadGrass = "Episode1/Floor_DeadGrass";

        // A square face of the given texture, 320 units (10 meters) on a side, at height 0, facing along normal.
        // With luxelScale above 1 it is the wide ground of the town.
        LightmapAtlas BuildSquareFace(const std::string& textureName, const glm::dvec3& normal = {0.0, 0.0, 1.0},
                                      double luxelScale = 1.0)
        {
            const LightmapFaceSource source{
                .polygon = {{0.0, 0.0, 0.0}, {320.0, 0.0, 0.0}, {320.0, 320.0, 0.0}, {0.0, 320.0, 0.0}},
                .normal = normal,
                .textureName = textureName,
                .luxelScale = luxelScale,
            };
            return BuildLightmapAtlas(std::span(&source, 1));
        }

        // A box brush in game meters made of a box in map units.
        CollisionBrush BuildMapBox(const glm::dvec3& minimum, const glm::dvec3& maximum)
        {
            const glm::dvec3 a = ConvertMapPositionPrecise(minimum);
            const glm::dvec3 b = ConvertMapPositionPrecise(maximum);
            const glm::dvec3 low = glm::min(a, b);
            const glm::dvec3 high = glm::max(a, b);
            return CreateBoxCollisionBrush((low + high) / 2.0, (high - low) / 2.0);
        }
    }

    TEST(LevelGrass, GrowsAsManyTuftsAsTheDensityAsks)
    {
        // 100 square meters at 5 tufts a square meter: about 500 tufts.
        const Renderer::MeshData mesh = BuildGrassMesh(BuildSquareFace(DeadGrass), {});

        ASSERT_EQ(mesh.vertices.size() % VerticesPerTuft, 0u);
        const std::size_t tuftCount = mesh.vertices.size() / VerticesPerTuft;
        EXPECT_GT(tuftCount, 460u);
        EXPECT_LT(tuftCount, 540u);
        // Two triangles each way per quad.
        EXPECT_EQ(mesh.indices.size(), tuftCount * 3 * 12);
    }

    TEST(LevelGrass, GraveEarthGrowsFewerTufts)
    {
        // 100 square meters at 3 tufts a square meter: about 300 tufts.
        const std::size_t tuftCount =
            BuildGrassMesh(BuildSquareFace("Episode1/Floor_GraveEarth"), {}).vertices.size() / VerticesPerTuft;
        EXPECT_GT(tuftCount, 270u);
        EXPECT_LT(tuftCount, 330u);
    }

    TEST(LevelGrass, GrowsOnlyOnGroundThatFacesUp)
    {
        EXPECT_TRUE(BuildGrassMesh(BuildSquareFace("Episode1/Floor_WetFlagstone"), {}).vertices.empty());
        EXPECT_TRUE(BuildGrassMesh(BuildSquareFace(DeadGrass, {1.0, 0.0, 0.0}), {}).vertices.empty());
        EXPECT_TRUE(BuildGrassMesh(BuildSquareFace(DeadGrass, {0.0, 0.0, -1.0}), {}).vertices.empty());
    }

    TEST(LevelGrass, WideGroundOfTheTownGrowsThinnerGrassOnlyInsideItsAreas)
    {
        const LightmapAtlas wide = BuildSquareFace(DeadGrass, {0.0, 0.0, 1.0}, 8.0);

        // No areas: no grass at all.
        EXPECT_TRUE(BuildGrassMesh(wide, {}).vertices.empty());

        // The west half of the square (50 square meters) at 0.35 of 5 tufts a square meter: about 88 tufts, every root
        // in that half.
        GrassSettings settings;
        settings.wideGroundAreas = {glm::dvec4(-10.0, -10.0, 160.0, 330.0)};
        const Renderer::MeshData mesh = BuildGrassMesh(wide, {}, settings);
        const std::size_t tuftCount = mesh.vertices.size() / VerticesPerTuft;
        EXPECT_GT(tuftCount, 65u);
        EXPECT_LT(tuftCount, 110u);
        for (const auto& vertex : mesh.vertices)
            EXPECT_LT(vertex.position.x * 32.0f, 160.0f + 16.0f);  // game x is map x in meters; a tuft reaches out a little
    }

    TEST(LevelGrass, SameSeedGivesTheSameGrass)
    {
        const LightmapAtlas atlas = BuildSquareFace(DeadGrass);
        const Renderer::MeshData first = BuildGrassMesh(atlas, {});
        const Renderer::MeshData second = BuildGrassMesh(atlas, {});
        const Renderer::MeshData other = BuildGrassMesh(atlas, {}, GrassSettings{.seed = 2});

        ASSERT_EQ(first.vertices.size(), second.vertices.size());
        for (std::size_t vertex = 0; vertex < first.vertices.size(); ++vertex)
            EXPECT_EQ(first.vertices[vertex].position, second.vertices[vertex].position);
        ASSERT_FALSE(other.vertices.empty());
        EXPECT_NE(first.vertices[0].position, other.vertices[0].position);
    }

    TEST(LevelGrass, NoTuftGrowsInsideABrush)
    {
        // A wall over the west half of the face (x 0..160), standing on it.
        const std::vector<CollisionBrush> brushes{BuildMapBox({0.0, 0.0, -16.0}, {160.0, 320.0, 64.0})};
        const Renderer::MeshData mesh = BuildGrassMesh(BuildSquareFace(DeadGrass), brushes);

        const std::size_t tuftCount = mesh.vertices.size() / VerticesPerTuft;
        EXPECT_GT(tuftCount, 210u);
        EXPECT_LT(tuftCount, 290u);
        // The root of a tuft is the middle of the bottom edge of its first quad (vertices 0 and 1).
        const float wallEast = ConvertMapPosition({160.0, 0.0, 0.0}).x;
        for (std::size_t first = 0; first < mesh.vertices.size(); first += VerticesPerTuft)
        {
            const glm::vec3 root = (mesh.vertices[first].position + mesh.vertices[first + 1].position) / 2.0f;
            EXPECT_GT(root.x, wallEast);
        }
    }

    TEST(LevelGrass, TuftsStandUpAndTakeTheLightOfTheirRoot)
    {
        const LightmapAtlas atlas = BuildSquareFace(DeadGrass);
        const GrassSettings settings;
        const Renderer::MeshData mesh = BuildGrassMesh(atlas, {}, settings);
        ASSERT_FALSE(mesh.vertices.empty());

        const glm::vec3 up = ConvertMapDirection({0.0, 0.0, 1.0});
        for (std::size_t first = 0; first < mesh.vertices.size(); first += VerticesPerTuft)
        {
            // The tips (vertex 2 of a quad) stand above the roots (vertex 1) by the height of the tuft.
            const float height = mesh.vertices[first + 2].position.y - mesh.vertices[first + 1].position.y;
            const float rootDepth = 0.5f / 32.0f;
            EXPECT_GE(height, settings.minimumHeight + rootDepth - 1e-4);
            EXPECT_LE(height, settings.maximumHeight + rootDepth + 1e-4);

            // The light of the root, on every vertex of the tuft, and the normal straight up.
            const glm::vec3 root = (mesh.vertices[first].position + mesh.vertices[first + 1].position) / 2.0f;
            const glm::dvec3 mapRoot(root.x * 32.0, -root.z * 32.0, 0.0);
            const glm::vec2 expected = CalculateLightmapTexCoord(atlas.faces[0], atlas.luxelSize, mapRoot);
            for (std::size_t vertex = first; vertex < first + VerticesPerTuft; ++vertex)
            {
                EXPECT_NEAR(mesh.vertices[vertex].lightmapTexCoord.x, expected.x, 1e-3f);
                EXPECT_NEAR(mesh.vertices[vertex].lightmapTexCoord.y, expected.y, 1e-3f);
                EXPECT_EQ(mesh.vertices[vertex].normal, up);
            }
        }
    }

    TEST(LevelGrass, NoTuftHangsOverTheBareFloorBesideTheGrass)
    {
        // Dead grass from x 0 to 320 and paving beside it from 320 to 640, at the same height.
        const std::vector<LightmapFaceSource> sources{
            {.polygon = {{0.0, 0.0, 0.0}, {320.0, 0.0, 0.0}, {320.0, 320.0, 0.0}, {0.0, 320.0, 0.0}},
             .textureName = DeadGrass},
            {.polygon = {{320.0, 0.0, 0.0}, {640.0, 0.0, 0.0}, {640.0, 320.0, 0.0}, {320.0, 320.0, 0.0}},
             .textureName = "Episode1/Floor_MossyFlagstone"},
        };
        const GrassSettings settings;
        const Renderer::MeshData mesh = BuildGrassMesh(BuildLightmapAtlas(sources), {}, settings);
        ASSERT_FALSE(mesh.vertices.empty());

        // Every root keeps most of the half width of its tuft (half its height) away from the paving; the narrowest
        // tufts may come as near as 80% of their own half width.
        const double nearest = 32.0 * settings.minimumHeight / 2.0 * 0.8;
        for (std::size_t first = 0; first < mesh.vertices.size(); first += VerticesPerTuft)
        {
            const glm::vec3 root = (mesh.vertices[first].position + mesh.vertices[first + 1].position) / 2.0f;
            EXPECT_LT(root.x * 32.0, 320.0 - nearest + 1e-3);
        }
    }

    TEST(LevelGrass, TuftsShowEveryKindOfTheTextureOneSquareEach)
    {
        const Renderer::MeshData mesh = BuildGrassMesh(BuildSquareFace(DeadGrass), {});
        ASSERT_FALSE(mesh.vertices.empty());

        std::array<int, GrassKindCount> counts{};
        for (std::size_t first = 0; first < mesh.vertices.size(); first += 4)
        {
            // A quad spans exactly one square of the texture across, mirrored or not.
            const float left = std::min(mesh.vertices[first].texCoord.x, mesh.vertices[first + 1].texCoord.x);
            const float right = std::max(mesh.vertices[first].texCoord.x, mesh.vertices[first + 1].texCoord.x);
            EXPECT_NEAR(right - left, 1.0f / GrassKindCount, 1e-6f);
            const int kind = static_cast<int>(std::lround(left * GrassKindCount));
            ASSERT_GE(kind, 0);
            ASSERT_LT(kind, GrassKindCount);
            ++counts[static_cast<std::size_t>(kind)];
        }
        for (const int count : counts)
            EXPECT_GT(count, 0);
    }

    TEST(LevelGrass, ShadowOfATuftIsANarrowerLowerQuadOnItsRoot)
    {
        const Renderer::MeshData mesh = BuildGrassMesh(BuildSquareFace(DeadGrass), {});
        const std::vector<glm::vec3> casters = BuildGrassShadowCasters(mesh);

        // Two triangles of three corners for every quad of four vertices.
        ASSERT_EQ(casters.size(), mesh.vertices.size() / 4 * 6);
        for (std::size_t quad = 0; quad * 4 < mesh.vertices.size(); ++quad)
        {
            const glm::vec3& bottomLeft = mesh.vertices[quad * 4].position;
            const glm::vec3& bottomRight = mesh.vertices[quad * 4 + 1].position;
            const glm::vec3& topLeft = mesh.vertices[quad * 4 + 3].position;
            const glm::vec3* corners = &casters[quad * 6];

            // The bottom edge: GrassShadowWidth of the quad, around the middle of its bottom edge.
            EXPECT_NEAR(glm::distance(corners[0], corners[1]), glm::distance(bottomLeft, bottomRight) * GrassShadowWidth,
                        1e-5f);
            const glm::vec3 middle = (corners[0] + corners[1]) / 2.0f;
            EXPECT_NEAR(glm::distance(middle, (bottomLeft + bottomRight) / 2.0f), 0.0f, 1e-5f);

            // The top: GrassShadowHeight of the quad above the bottom.
            EXPECT_NEAR(corners[2].y - corners[1].y, (topLeft.y - bottomLeft.y) * GrassShadowHeight, 1e-5f);
        }
    }

    TEST(LevelGrass, ChunksHoldEveryTuftOnceInTheSquareOfItsRoot)
    {
        // 10 x 10 m of grass in squares of 4 m: 3 x 3 squares (the last row and column 2 m wide).
        const Renderer::MeshData grass = BuildGrassMesh(BuildSquareFace(DeadGrass), {});
        const std::vector<GrassChunk> chunks = SplitGrassIntoChunks(grass, 4.0f);
        EXPECT_EQ(chunks.size(), 9u);

        std::size_t vertexCount = 0;
        std::size_t indexCount = 0;
        for (const GrassChunk& chunk : chunks)
        {
            vertexCount += chunk.mesh.vertices.size();
            indexCount += chunk.mesh.indices.size();
            for (const std::uint32_t index : chunk.mesh.indices)
                ASSERT_LT(index, chunk.mesh.vertices.size());

            // The roots of all its tufts in one square, and all its vertices inside its sphere.
            const glm::vec3 firstRoot = (chunk.mesh.vertices[0].position + chunk.mesh.vertices[1].position) / 2.0f;
            for (std::size_t first = 0; first < chunk.mesh.vertices.size(); first += VerticesPerTuft)
            {
                const glm::vec3 root = (chunk.mesh.vertices[first].position + chunk.mesh.vertices[first + 1].position) / 2.0f;
                EXPECT_EQ(std::floor(root.x / 4.0f), std::floor(firstRoot.x / 4.0f));
                EXPECT_EQ(std::floor(root.z / 4.0f), std::floor(firstRoot.z / 4.0f));
            }
            for (const Renderer::MeshVertex& vertex : chunk.mesh.vertices)
                EXPECT_LE(glm::distance(vertex.position, chunk.center), chunk.radius);
        }
        EXPECT_EQ(vertexCount, grass.vertices.size());
        EXPECT_EQ(indexCount, grass.indices.size());
    }
}
