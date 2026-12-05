#include "World/LightmapAtlas.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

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

        // 64 units at 8 per luxel: luxels at 0, 8, ..., 64 (9 of them), and a border on both sides.
        EXPECT_EQ(atlas.faces[0].size, glm::ivec2(9 + 2, 5 + 2));
        EXPECT_EQ(atlas.usedLuxelCount, 11 * 7);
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
        // Four floors of 400 x 400 m: at 8 units per luxel each would need 1600 x 1600 luxels.
        std::vector<LightmapFaceSource> faces;
        for (int i = 0; i < 4; ++i)
            faces.push_back(Floor(0.0, 0.0, 12800.0, 12800.0));
        const LightmapAtlas atlas = BuildLightmapAtlas(faces);

        EXPECT_GT(atlas.luxelSize, LightmapLuxelSize);
        EXPECT_LE(atlas.usedLuxelCount, LightmapAtlasSize * LightmapAtlasSize);
    }
}
