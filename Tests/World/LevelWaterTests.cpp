#include "World/BrushGeometry.h"
#include "World/LevelWater.h"

#include <gtest/gtest.h>
#include <glm/geometric.hpp>

#include <cmath>

namespace Abomination::World
{
    namespace
    {
        // A box of water as Tools/LevelBuilder/Water.cs makes it: the top of water, the other faces nodraw. middle and
        // halfSize in map units.
        MapBrush MakeWaterBox(const glm::dvec3& middle, const glm::dvec3& halfSize)
        {
            const std::array<glm::dvec3, 3> axes = {glm::dvec3(1.0, 0.0, 0.0), glm::dvec3(0.0, 1.0, 0.0),
                                                    glm::dvec3(0.0, 0.0, 1.0)};
            MapBrush brush = MakeBoxBrush(middle, axes, halfSize, std::string(NoDrawTextureName));
            // The top and the bottom: the faces whose plane is level (the bottom looks down and must be left out).
            for (MapFace& face : brush.faces)
            {
                const glm::dvec3 normal =
                    glm::cross(face.points[1] - face.points[0], face.points[2] - face.points[0]);
                if (std::abs(normal.x) < 1e-9 && std::abs(normal.y) < 1e-9)
                    face.textureName = "Episode1/Water";
            }
            return brush;
        }
    }

    TEST(LevelWater, MapWithoutWaterHasNoSurface)
    {
        MapData map;
        map.entities.push_back(MapEntity{.properties = {{"classname", "worldspawn"}}});
        EXPECT_FALSE(BuildWaterSurface(map).has_value());
    }

    TEST(LevelWater, OnlyTheTopOfTheWaterIsDrawnFacingUp)
    {
        // A box 2 m by 4 m whose top is at map height -128 (-4 m in the game); its bottom has the texture of water too,
        // but looks down, so it is left out like the nodraw walls.
        MapData map;
        map.entities.push_back(MapEntity{.properties = {{"classname", std::string(WaterClassName)}},
                                         .brushes = {MakeWaterBox({0.0, 0.0, -144.0}, {32.0, 64.0, 16.0})}});
        const std::optional<WaterSurfaceData> water = BuildWaterSurface(map);
        ASSERT_TRUE(water.has_value());
        EXPECT_EQ(water->textureName, "Episode1/Water");

        // One rectangle: 4 corners, 2 triangles, all at the height of the top.
        ASSERT_EQ(water->mesh.vertices.size(), 4u);
        ASSERT_EQ(water->mesh.indices.size(), 6u);
        for (const Renderer::MeshVertex& vertex : water->mesh.vertices)
            EXPECT_NEAR(vertex.position.y, -4.0f, 1e-5f);

        // Every triangle is counterclockwise seen from above (its normal points up), as OpenGL wants the front of a face.
        for (std::size_t index = 0; index < water->mesh.indices.size(); index += 3)
        {
            const glm::vec3 a = water->mesh.vertices[water->mesh.indices[index]].position;
            const glm::vec3 b = water->mesh.vertices[water->mesh.indices[index + 1]].position;
            const glm::vec3 c = water->mesh.vertices[water->mesh.indices[index + 2]].position;
            EXPECT_GT(glm::cross(b - a, c - a).y, 0.0f);
        }
    }

    TEST(LevelWater, ShoreDistancesGrowAwayFromAPile)
    {
        // Water 8 m square at height 0 (two triangles are enough: only the corners and the height are read), and a pile
        // 0.5 m square from the bed up through the water in its middle.
        Renderer::MeshData water;
        for (const glm::vec2 corner : {glm::vec2(0.0f, 0.0f), glm::vec2(8.0f, 0.0f), glm::vec2(8.0f, -8.0f),
                                       glm::vec2(0.0f, -8.0f)})
            water.vertices.push_back(Renderer::MeshVertex{.position = glm::vec3(corner.x, 0.0f, corner.y)});
        water.indices = {0, 1, 2, 0, 2, 3};
        const std::vector<CollisionBrush> brushes = {CreateBoxCollisionBrush({4.0, 0.0, -4.0}, {0.25, 2.0, 0.25})};

        const ShoreDistances shore = BuildShoreDistances(water, brushes);
        ASSERT_GT(shore.width, 0);
        ASSERT_EQ(shore.texels.size(), static_cast<std::size_t>(shore.width) * shore.height);

        // The distance at a point (east, north meters) as stored, in meters.
        const auto distanceAt = [&](float east, float north)
        {
            const int column = static_cast<int>((east - shore.corner.x) / ShoreTexelSize);
            const int row = static_cast<int>((north - shore.corner.y) / ShoreTexelSize);
            return shore.texels[static_cast<std::size_t>(row) * shore.width + column] / 255.0f * MaxShoreDistance;
        };
        // North is -z: the pile is at (4, 4) seen from above. The distances go from the middle of a texel to the middle of
        // the nearest solid one: the texel at 5.375 east is 1.25 m from the one at 4.125, the last of the pile.
        EXPECT_EQ(distanceAt(4.0f, 4.0f), 0.0f);
        EXPECT_NEAR(distanceAt(5.3f, 4.1f), 1.25f, 0.02f);
        EXPECT_NEAR(distanceAt(4.1f, 6.3f), 2.25f, 0.02f);
        EXPECT_NEAR(distanceAt(0.1f, 0.1f), MaxShoreDistance, 0.01f);
    }

    TEST(LevelWater, APierCoversTheWaterUnderIt)
    {
        // Water 12 m square at height 0, a deck 3 m wide over it from west to east (1 m up, 30 cm thick, in the middle
        // of the water) and a roof 7 m up over the east part of it, in the south.
        Renderer::MeshData water;
        for (const glm::vec2 corner : {glm::vec2(0.0f, 0.0f), glm::vec2(12.0f, 0.0f), glm::vec2(12.0f, -12.0f),
                                       glm::vec2(0.0f, -12.0f)})
            water.vertices.push_back(Renderer::MeshVertex{.position = glm::vec3(corner.x, 0.0f, corner.y)});
        water.indices = {0, 1, 2, 0, 2, 3};
        const std::vector<CollisionBrush> brushes = {
            CreateBoxCollisionBrush({6.0, 1.15, -6.0}, {6.0, 0.15, 1.5}),
            CreateBoxCollisionBrush({9.0, 7.15, -1.5}, {2.0, 0.15, 1.5}),
        };

        const ShoreDistances shore = BuildShoreDistances(water, brushes);
        ASSERT_EQ(shore.cover.size(), static_cast<std::size_t>(shore.width) * shore.height);

        // The cover at a point (east, north meters), 0..1.
        const auto coverAt = [&](float east, float north)
        {
            const int column = static_cast<int>((east - shore.corner.x) / ShoreTexelSize);
            const int row = static_cast<int>((north - shore.corner.y) / ShoreTexelSize);
            return shore.cover[static_cast<std::size_t>(row) * shore.width + column] / 255.0f;
        };
        // In the middle under the deck all of it is covered, past its edges (blurred over a meter) none.
        EXPECT_NEAR(coverAt(6.0f, 6.0f), 1.0f, 0.01f);
        EXPECT_NEAR(coverAt(6.0f, 2.0f), 0.0f, 0.01f);
        // Its edge (north 4.5 m) is half covered, the blur spreading it both ways.
        EXPECT_GT(coverAt(6.1f, 4.5f), 0.3f);
        EXPECT_LT(coverAt(6.1f, 4.5f), 0.7f);
        // Under the high roof less: the sky comes in from the sides.
        EXPECT_GT(coverAt(9.0f, 1.5f), 0.4f);
        EXPECT_LT(coverAt(9.0f, 1.5f), 0.8f);
        // The deck is over the water, not in it: no shore there.
        EXPECT_GT(shore.texels[static_cast<std::size_t>((6.0f - shore.corner.y) / ShoreTexelSize) * shore.width +
                               static_cast<std::size_t>((6.0f - shore.corner.x) / ShoreTexelSize)], 250);
    }

    TEST(LevelWater, WaterIsNotPartOfTheWorld)
    {
        // Water is not solid and not in the lightmap: GatherWorld takes the brushes of the world and its groups only.
        MapData map;
        map.entities.push_back(MapEntity{.properties = {{"classname", "worldspawn"}}});
        map.entities.push_back(MapEntity{.properties = {{"classname", std::string(WaterClassName)}},
                                         .brushes = {MakeWaterBox({0.0, 0.0, -144.0}, {32.0, 64.0, 16.0})}});
        const std::optional<MapEntity> world = GatherWorld(map);
        ASSERT_TRUE(world.has_value());
        EXPECT_TRUE(world->brushes.empty());
    }

    TEST(LevelWater, OpenWaterIsFoundOnlyWhereThereIsWater)
    {
        // Water 20 m square at height -1, its eastern half filled with land.
        Renderer::MeshData water;
        for (const glm::vec2 corner : {glm::vec2(0.0f, 0.0f), glm::vec2(20.0f, 0.0f), glm::vec2(20.0f, -20.0f),
                                       glm::vec2(0.0f, -20.0f)})
            water.vertices.push_back(Renderer::MeshVertex{.position = glm::vec3(corner.x, -1.0f, corner.y)});
        water.indices = {0, 1, 2, 0, 2, 3};
        const std::vector<CollisionBrush> brushes = {CreateBoxCollisionBrush({16.0, 0.0, -10.0}, {6.0, 2.0, 12.0})};

        const std::vector<glm::vec3> places = FindOpenWater(water, BuildShoreDistances(water, brushes));
        ASSERT_FALSE(places.empty());
        for (const glm::vec3& place : places)
        {
            EXPECT_EQ(place.y, -1.0f);
            EXPECT_GE(place.x, 0.0f);
            EXPECT_LE(place.x, 10.0f - OpenWaterShore + ShoreTexelSize);
            EXPECT_LE(place.z, 0.0f);
            EXPECT_GE(place.z, -20.0f);
        }
        EXPECT_TRUE(FindOpenWater({}, {}).empty());
    }
}
