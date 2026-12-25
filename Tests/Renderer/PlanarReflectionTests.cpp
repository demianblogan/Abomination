#include "Renderer/PlanarReflection.h"

#include <gtest/gtest.h>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>

namespace Abomination::Renderer
{
    namespace
    {
        constexpr float Tolerance = 1e-5f;

        void ExpectNear(const glm::vec3& actual, const glm::vec3& expected)
        {
            EXPECT_NEAR(actual.x, expected.x, Tolerance);
            EXPECT_NEAR(actual.y, expected.y, Tolerance);
            EXPECT_NEAR(actual.z, expected.z, Tolerance);
        }
    }

    TEST(PlanarReflection, MirrorTurnsHeightOverTheWaterIntoDepthUnderIt)
    {
        // Water at -4 m: a point 3 m over it goes 3 m under it; a point on it stays; x and z never change.
        const glm::mat4 mirror = CalculateMirrorMatrix(-4.0f);
        ExpectNear(glm::vec3(mirror * glm::vec4(2.0f, -1.0f, 5.0f, 1.0f)), glm::vec3(2.0f, -7.0f, 5.0f));
        ExpectNear(glm::vec3(mirror * glm::vec4(-3.0f, -4.0f, 1.0f, 1.0f)), glm::vec3(-3.0f, -4.0f, 1.0f));
        // A direction (w = 0) only turns its vertical part round.
        ExpectNear(glm::vec3(mirror * glm::vec4(0.0f, 1.0f, 1.0f, 0.0f)), glm::vec3(0.0f, -1.0f, 1.0f));
    }

    TEST(PlanarReflection, MirrorInAnyPlane)
    {
        // A level plane: the same as the mirror of the water at that height.
        const glm::vec4 point(2.0f, -1.0f, 5.0f, 1.0f);
        ExpectNear(glm::vec3(CalculateMirrorMatrix(glm::vec3(7.0f, -4.0f, 3.0f), glm::vec3(0.0f, 1.0f, 0.0f)) * point),
                   glm::vec3(CalculateMirrorMatrix(-4.0f) * point));

        // The plane x = y (tilted by 45 degrees): x and y change places.
        const glm::vec3 normal = glm::normalize(glm::vec3(-1.0f, 1.0f, 0.0f));
        ExpectNear(glm::vec3(CalculateMirrorMatrix(glm::vec3(3.0f, 3.0f, 0.0f), normal) * point),
                   glm::vec3(-1.0f, 2.0f, 5.0f));
    }

    TEST(PlanarReflection, MirroredViewSeesThePointWhereItsReflectionIs)
    {
        // The eyes 2 m over water at 0, looking along -z. A tower top 10 m away and 5 m high is seen by the mirrored
        // eyes where the eyes see the point 5 m under the water: its reflection.
        const View view{.viewMatrix = glm::lookAt(glm::vec3(0.0f, 2.0f, 0.0f), glm::vec3(0.0f, 2.0f, -1.0f),
                                                  glm::vec3(0.0f, 1.0f, 0.0f)),
                        .position = glm::vec3(0.0f, 2.0f, 0.0f)};
        const View mirrored = MirrorView(view, 0.0f);
        const glm::vec4 tower(0.0f, 5.0f, -10.0f, 1.0f);
        const glm::vec4 reflection(0.0f, -5.0f, -10.0f, 1.0f);
        ExpectNear(glm::vec3(mirrored.viewMatrix * tower), glm::vec3(view.viewMatrix * reflection));
        ExpectNear(mirrored.position, glm::vec3(0.0f, -2.0f, 0.0f));
    }

    TEST(PlanarReflection, MirroredViewTurnsFacesInsideOut)
    {
        // A mirror has a negative determinant: the corners of every face go round the other way.
        const View mirrored = MirrorView(View{}, 1.0f);
        EXPECT_LT(glm::determinant(glm::mat3(mirrored.viewMatrix)), 0.0f);
    }
}
