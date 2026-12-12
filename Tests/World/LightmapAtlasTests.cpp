#include "World/LightmapAtlas.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <vector>

namespace Abomination::World
{
    namespace
    {
        // A floor of width x depth units at height 0, facing up.
        LightmapFaceSource Floor(double x, double y, double width, double depth)
        {
            return LightmapFaceSource{
                .polygon = {{x, y, 0.0}, {x + width, y, 0.0}, {x + width, y + depth, 0.0}, {x, y + depth, 0.0}},
                .normal = {0.0, 0.0, 1.0},
                .textureName = "Floor",
            };
        }
    }

    TEST(LightmapAtlas, FaceGetsALuxelEveryLuxelSizeAndBorders)
    {
        const std::vector<LightmapFaceSource> faces = {Floor(0.0, 0.0, 64.0, 32.0)};
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);

        ASSERT_EQ(atlas.faces.size(), 1u);
        EXPECT_DOUBLE_EQ(atlas.luxelSize, LightmapLuxelSize);

        // 64 units at 4 per luxel: luxels at 0, 4, ..., 64 (17 of them), and a border on both sides.
        EXPECT_EQ(atlas.faces[0].size, glm::ivec2(17 + 2, 9 + 2));
        EXPECT_EQ(atlas.usedLuxelCount, 19 * 11);
    }

    TEST(LightmapAtlas, AScaledFaceGetsItsLuxelsFurtherApart)
    {
        // The same floor twice, the second with a luxel every 8 * 4 = 32 units.
        LightmapFaceSource coarse = Floor(0.0, 100.0, 64.0, 32.0);
        coarse.luxelScale = 8.0;
        const std::vector<LightmapFaceSource> faces = {Floor(0.0, 0.0, 64.0, 32.0), coarse};
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);

        ASSERT_EQ(atlas.faces.size(), 2u);
        EXPECT_DOUBLE_EQ(atlas.luxelSize, LightmapLuxelSize);
        EXPECT_EQ(atlas.faces[0].size, glm::ivec2(17 + 2, 9 + 2));

        // 64 units at 32 per luxel: luxels at 0, 32, 64; 32 units: at 0 and 32. Plus the borders.
        const LightmapFace& face = atlas.faces[1];
        EXPECT_EQ(face.size, glm::ivec2(3 + 2, 2 + 2));

        // The far corner lies on the last luxel, in the middle of its texel, and the luxel (2, 1) at that corner.
        const glm::vec2 corner = CalculateLightmapTexCoord(face, atlas.luxelSize, {64.0, 132.0, 0.0});
        const glm::vec2 expected = (glm::vec2(face.position) + glm::vec2(LightmapBorder) + glm::vec2(2.5f, 1.5f)) /
                                   static_cast<float>(LightmapAtlasSize);
        EXPECT_NEAR(corner.x, expected.x, 1e-6f);
        EXPECT_NEAR(corner.y, expected.y, 1e-6f);
        const glm::dvec3 luxel = CalculateLuxelPosition(face, atlas.luxelSize, 1.0, 0.0);
        EXPECT_NEAR(luxel.x, 32.0, 1e-9);
    }

    TEST(LightmapAtlas, CornersFallOnTheCentersOfTheirLuxels)
    {
        const std::vector<LightmapFaceSource> faces = {Floor(100.0, 200.0, 64.0, 64.0)};
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);
        const LightmapFace& face = atlas.faces[0];

        // Every corner lies on a luxel, so its coordinates are at the middle of a texel inside the rectangle of the face,
        // past the border.
        for (const glm::dvec3& corner : face.polygon)
        {
            const glm::dvec2 texel =
                glm::dvec2(CalculateLightmapTexCoord(face, atlas.luxelSize, corner)) * double{LightmapAtlasSize};
            EXPECT_NEAR(texel.x - std::floor(texel.x), 0.5, 1e-3);
            EXPECT_NEAR(texel.y - std::floor(texel.y), 0.5, 1e-3);
            EXPECT_GE(texel.x, face.position.x + LightmapBorder);
            EXPECT_LT(texel.x, face.position.x + face.size.x - LightmapBorder);
            EXPECT_GE(texel.y, face.position.y + LightmapBorder);
            EXPECT_LT(texel.y, face.position.y + face.size.y - LightmapBorder);
        }
    }

    TEST(LightmapAtlas, WallsGetALevelAxisAlongTheFloor)
    {
        // A wall facing +Y.
        const std::vector<LightmapFaceSource> faces = {LightmapFaceSource{
            .polygon = {{0.0, 0.0, 0.0}, {0.0, 0.0, 128.0}, {64.0, 0.0, 128.0}, {64.0, 0.0, 0.0}},
            .normal = {0.0, 1.0, 0.0},
        }};
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);
        const LightmapFace& face = atlas.faces[0];

        EXPECT_NEAR(face.uAxis.z, 0.0, 1e-9);
        EXPECT_NEAR(std::abs(face.vAxis.z), 1.0, 1e-9);
        EXPECT_NEAR(glm::dot(face.uAxis, face.normal), 0.0, 1e-9);
    }

    TEST(LightmapAtlas, FacesDoNotOverlap)
    {
        std::vector<LightmapFaceSource> faces;
        for (int i = 0; i < 200; ++i)
            faces.push_back(Floor(0.0, 0.0, 32.0 + (i % 7) * 40.0, 16.0 + (i % 5) * 56.0));
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);

        for (std::size_t a = 0; a < atlas.faces.size(); ++a)
        {
            const LightmapFace& first = atlas.faces[a];
            EXPECT_LE(first.position.x + first.size.x, LightmapAtlasSize);
            EXPECT_LE(first.position.y + first.size.y, LightmapAtlasSize);
            for (std::size_t b = a + 1; b < atlas.faces.size(); ++b)
            {
                const LightmapFace& second = atlas.faces[b];
                const bool apart = first.position.x + first.size.x <= second.position.x ||
                                   second.position.x + second.size.x <= first.position.x ||
                                   first.position.y + first.size.y <= second.position.y ||
                                   second.position.y + second.size.y <= first.position.y;
                EXPECT_TRUE(apart) << "faces " << a << " and " << b;
            }
        }
    }

    TEST(LightmapAtlas, TooLargeLevelIsLaidOutMoreCoarsely)
    {
        // Four floors of 400 x 400 m: at 4 units per luxel each would need 3200 x 3200 luxels.
        std::vector<LightmapFaceSource> faces;
        for (int i = 0; i < 4; ++i)
            faces.push_back(Floor(0.0, 0.0, 12800.0, 12800.0));
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);

        EXPECT_GT(atlas.luxelSize, LightmapLuxelSize);
        EXPECT_LE(atlas.usedLuxelCount, LightmapAtlasSize * LightmapAtlasSize);
    }

    TEST(LightmapAtlas, LuxelInsideTheFaceStaysOnItsGrid)
    {
        const std::vector<LightmapFaceSource> faces = {Floor(0.0, 0.0, 64.0, 64.0)};
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);

        // The luxel (2, 3) is 2 and 3 luxels (4 units each) from the corner, on the floor.
        const glm::dvec3 position = CalculateLuxelPosition(atlas.faces[0], atlas.luxelSize, 2, 3);
        EXPECT_NEAR(position.x, 8.0, 1e-9);
        EXPECT_NEAR(position.y, 12.0, 1e-9);
        EXPECT_NEAR(position.z, 0.0, 1e-9);
    }

    TEST(LightmapAtlas, LuxelOnTheCornerIsMovedInside)
    {
        const std::vector<LightmapFaceSource> faces = {Floor(0.0, 0.0, 64.0, 64.0)};
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);

        // The luxel (0, 0) lies on the corner, where two walls would stand: it is moved a unit away from both edges.
        const glm::dvec3 position = CalculateLuxelPosition(atlas.faces[0], atlas.luxelSize, 0, 0);
        EXPECT_NEAR(position.x, 1.0, 1e-9);
        EXPECT_NEAR(position.y, 1.0, 1e-9);
        EXPECT_NEAR(position.z, 0.0, 1e-9);
    }

    TEST(LightmapAtlas, LuxelOutsideATriangleIsMovedOntoIt)
    {
        // A triangle with corners (0, 0), (64, 0) and (0, 64): its grid is the square, half of it outside.
        const std::vector<LightmapFaceSource> faces = {LightmapFaceSource{
            .polygon = {{0.0, 0.0, 0.0}, {64.0, 0.0, 0.0}, {0.0, 64.0, 0.0}},
            .normal = {0.0, 0.0, 1.0},
        }};
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);

        // The luxel at (64, 64) is outside; the nearest point of the triangle is (32, 32) on its long edge, and the luxel
        // goes there and a unit inside, towards the corner (0, 0).
        const glm::dvec3 position = CalculateLuxelPosition(atlas.faces[0], atlas.luxelSize, 16, 16);
        const double inside = 1.0 / std::sqrt(2.0);
        EXPECT_NEAR(position.x, 32.0 - inside, 1e-6);
        EXPECT_NEAR(position.y, 32.0 - inside, 1e-6);
        EXPECT_NEAR(position.z, 0.0, 1e-9);
    }
}

namespace Abomination::World
{
    TEST(LightmapAtlas, FaceKeepsItsFourStrongestFires)
    {
        // A floor of 4 x 4 m and five fires above its middle, from 5 m up to 1 m (game y): the lower, the stronger on the
        // floor. A sixth fire under the floor faces its back and does not reach it.
        LightmapAtlas atlas = BuildLightmapAtlas(std::vector<LightmapFaceSource>{Floor(0.0, 0.0, 128.0, 128.0)});
        std::vector<FireSource> fires;
        for (int index = 0; index < 5; ++index)
            fires.push_back(FireSource{.position = {2.0f, 5.0f - static_cast<float>(index), -2.0f}});
        fires.push_back(FireSource{.position = {2.0f, -1.0f, -2.0f}});

        ChooseFaceFires(atlas, fires);

        // The fires 1, 2, 3 and 4 m up (numbers 4, 3, 2, 1), strongest first.
        const std::array<int, MaximumFiresPerFace> strongest{4, 3, 2, 1};
        EXPECT_EQ(atlas.faces[0].fires, strongest);
    }

    TEST(LightmapAtlas, FaceNoFireReachesHasNone)
    {
        LightmapAtlas atlas = BuildLightmapAtlas(std::vector<LightmapFaceSource>{Floor(0.0, 0.0, 128.0, 128.0)});

        // 20 m away, beyond its range of 10 m.
        const std::vector<FireSource> fires = {FireSource{.position = {22.0f, 1.0f, -2.0f}}};
        ChooseFaceFires(atlas, fires);

        const std::array<int, MaximumFiresPerFace> none{NoFire, NoFire, NoFire, NoFire};
        EXPECT_EQ(atlas.faces[0].fires, none);
    }
}
