#include "Renderer/ShadowMap.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace Abomination::Renderer
{
    namespace
    {
        // A point of the world in the clip space of the light, divided by w: x and y -1..1 across the shadow map, z its
        // depth -1..1 between the near plane and the range.
        glm::vec3 Project(const glm::mat4& matrix, const glm::vec3& point)
        {
            const glm::vec4 clip = matrix * glm::vec4(point, 1.0f);
            return glm::vec3(clip) / clip.w;
        }
    }

    TEST(ShadowMap, PointOnTheAxisOfTheSpotIsInTheMiddleOfTheMap)
    {
        // A spot at 1 m up, not turned: it shines along -Z.
        const glm::mat4 matrix =
            CalculateSpotShadowMatrix({0.0f, 1.0f, 0.0f}, glm::quat(1.0f, 0.0f, 0.0f, 0.0f), glm::radians(25.0f), 20.0f);

        const glm::vec3 near = Project(matrix, {0.0f, 1.0f, -2.0f});
        const glm::vec3 far = Project(matrix, {0.0f, 1.0f, -10.0f});
        EXPECT_NEAR(near.x, 0.0f, 1e-5f);
        EXPECT_NEAR(near.y, 0.0f, 1e-5f);

        // Farther is deeper, and both lie between the near plane and the range.
        EXPECT_LT(near.z, far.z);
        EXPECT_GT(near.z, -1.0f);
        EXPECT_LT(far.z, 1.0f);
    }

    TEST(ShadowMap, WholeConeOfTheSpotIsInTheMap)
    {
        // A point on the edge of the cone (25 degrees from the axis), to the right and up: inside the map, near its edge.
        const float angle = glm::radians(25.0f);
        const glm::mat4 matrix = CalculateSpotShadowMatrix(glm::vec3(0.0f), glm::quat(1.0f, 0.0f, 0.0f, 0.0f), angle, 20.0f);

        const glm::vec3 right = Project(matrix, {std::tan(angle) * 5.0f, 0.0f, -5.0f});
        const glm::vec3 up = Project(matrix, {0.0f, std::tan(angle) * 5.0f, -5.0f});
        EXPECT_GT(right.x, 0.8f);
        EXPECT_LT(right.x, 1.0f);
        EXPECT_GT(up.y, 0.8f);
        EXPECT_LT(up.y, 1.0f);
    }

    TEST(ShadowMap, TurnedSpotLooksWhereItPoints)
    {
        // Turned 90 degrees to the left (around +Y): it shines along -X; a point 3 m along -X is in the middle of its map,
        // and one behind it is not in front of it at all (w below 0).
        const glm::quat turned = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::mat4 matrix = CalculateSpotShadowMatrix(glm::vec3(0.0f), turned, glm::radians(25.0f), 20.0f);

        const glm::vec3 ahead = Project(matrix, {-3.0f, 0.0f, 0.0f});
        EXPECT_NEAR(ahead.x, 0.0f, 1e-5f);
        EXPECT_NEAR(ahead.y, 0.0f, 1e-5f);
        EXPECT_LT((matrix * glm::vec4(3.0f, 0.0f, 0.0f, 1.0f)).w, 0.0f);
    }

    TEST(ShadowMap, SunMapHoldsItsAreaAndTheShadowOfAPointLiesAlongTheRays)
    {
        // A sun from the south-east and above; an area 20 m on either side of a point, over 2048 texels.
        const glm::vec3 towardsSun = glm::normalize(glm::vec3(1.0f, 1.5f, 1.0f));
        const glm::vec3 center(10.0f, 0.0f, -30.0f);
        const glm::mat4 matrix = CalculateSunShadowMatrix(center, towardsSun, 20.0f, 2048);

        // The middle lies in the middle of the map (moved by at most a texel, 2 / 2048 of the width), at a depth inside it.
        const glm::vec3 middle = Project(matrix, center);
        EXPECT_NEAR(middle.x, 0.0f, 2.0f / 2048.0f);
        EXPECT_NEAR(middle.y, 0.0f, 2.0f / 2048.0f);
        EXPECT_GT(middle.z, -1.0f);
        EXPECT_LT(middle.z, 1.0f);

        // A point 3 m up along the rays falls on the same texel, nearer to the sun.
        const glm::vec3 above = Project(matrix, center + towardsSun * 3.0f);
        EXPECT_NEAR(above.x, middle.x, 1e-4f);
        EXPECT_NEAR(above.y, middle.y, 1e-4f);
        EXPECT_LT(above.z, middle.z);

        // A point 15 m to the side is still in the map.
        const glm::vec3 side = Project(matrix, center + glm::vec3(15.0f, 0.0f, 0.0f));
        EXPECT_LT(std::abs(side.x), 1.0f);
        EXPECT_LT(std::abs(side.y), 1.0f);
    }

    TEST(ShadowMap, SunMapMovesOnlyInWholeTexels)
    {
        // The area follows the eyes, but a step of a fifth of a texel (2 cm here) leaves the matrix as it was, so the
        // texels stay where they are on the ground and the edges of the shadows do not shimmer.
        const glm::vec3 towardsSun = glm::normalize(glm::vec3(1.0f, 1.5f, 1.0f));
        const float texel = 40.0f / 2048.0f;
        const glm::vec3 center(texel * 100.5f, 0.0f, 0.0f);
        const glm::mat4 before = CalculateSunShadowMatrix(center, towardsSun, 20.0f, 2048);
        const glm::vec3 moved = center + glm::vec3(texel * 0.05f, 0.0f, 0.0f);
        const glm::mat4 after = CalculateSunShadowMatrix(moved, towardsSun, 20.0f, 2048);

        const glm::vec3 point(3.0f, 0.0f, 4.0f);
        const glm::vec3 seenBefore = Project(before, point);
        const glm::vec3 seenAfter = Project(after, point);
        EXPECT_NEAR(seenBefore.x, seenAfter.x, 1e-4f);
        EXPECT_NEAR(seenBefore.y, seenAfter.y, 1e-4f);
    }

    TEST(ShadowMap, BoxSunMapHoldsTheWholeBoxAndItsNearestCornerFacesTheSun)
    {
        // The box of a level, 100 x 20 x 60 m, and a low sun from the south-east.
        const glm::vec3 towardsSun = glm::normalize(glm::vec3(1.0f, 0.6f, 0.8f));
        const glm::vec3 boxMinimum(-40.0f, -5.0f, -30.0f);
        const glm::vec3 boxMaximum(60.0f, 15.0f, 30.0f);
        const glm::mat4 matrix = CalculateBoxSunShadowMatrix(towardsSun, boxMinimum, boxMaximum);

        // Every corner lies in the map, its depth too (a little margin for rounding).
        for (int corner = 0; corner < 8; ++corner)
        {
            const glm::vec3 point((corner & 1) != 0 ? boxMaximum.x : boxMinimum.x,
                                  (corner & 2) != 0 ? boxMaximum.y : boxMinimum.y,
                                  (corner & 4) != 0 ? boxMaximum.z : boxMinimum.z);
            const glm::vec3 seen = Project(matrix, point);
            EXPECT_LE(std::abs(seen.x), 1.0001f);
            EXPECT_LE(std::abs(seen.y), 1.0001f);
            EXPECT_LE(std::abs(seen.z), 1.0001f);
        }

        // The corner nearest to the sun (all coordinates largest, as the sun is on that side) is the nearest in the map.
        EXPECT_NEAR(Project(matrix, boxMaximum).z, -1.0f, 1e-3f);
        EXPECT_NEAR(Project(matrix, boxMinimum).z, 1.0f, 1e-3f);
    }
}
