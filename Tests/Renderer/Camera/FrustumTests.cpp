#include "Renderer/Camera/Frustum.h"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

namespace Abomination::Renderer
{
    namespace
    {
        // A camera at the origin looking along -Z (as OpenGL), 90 degrees wide and high, from 0.1 to 100 m.
        Frustum MakeFrustum()
        {
            const glm::mat4 projection = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 100.0f);
            return CalculateFrustum(projection * glm::mat4(1.0f));
        }
    }

    TEST(Frustum, SphereInFrontIsVisible)
    {
        EXPECT_TRUE(IsSphereInFrustum(MakeFrustum(), glm::vec3(0.0f, 0.0f, -10.0f), 1.0f));
    }

    TEST(Frustum, SphereBehindTheCameraIsNot)
    {
        EXPECT_FALSE(IsSphereInFrustum(MakeFrustum(), glm::vec3(0.0f, 0.0f, 10.0f), 1.0f));
    }

    TEST(Frustum, SphereBeyondASideIsNotUnlessItReachesIn)
    {
        // 45 degrees to each side: at 10 m ahead the left side passes through x = -10. A sphere at x = -13 is 2.1 m from
        // it (3 m along x, times cos 45); a radius of 1 does not reach in, a radius of 3 does.
        const Frustum frustum = MakeFrustum();
        EXPECT_FALSE(IsSphereInFrustum(frustum, glm::vec3(-13.0f, 0.0f, -10.0f), 1.0f));
        EXPECT_TRUE(IsSphereInFrustum(frustum, glm::vec3(-13.0f, 0.0f, -10.0f), 3.0f));
    }

    TEST(Frustum, SphereBeyondTheFarPlaneIsNot)
    {
        EXPECT_FALSE(IsSphereInFrustum(MakeFrustum(), glm::vec3(0.0f, 0.0f, -150.0f), 1.0f));
    }

    TEST(Frustum, FollowsTheView)
    {
        // The camera turned to look along +X: what is ahead of it now is at +X.
        const glm::mat4 view = glm::lookAt(glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        const Frustum frustum =
            CalculateFrustum(glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 100.0f) * view);
        EXPECT_TRUE(IsSphereInFrustum(frustum, glm::vec3(10.0f, 0.0f, 0.0f), 1.0f));
        EXPECT_FALSE(IsSphereInFrustum(frustum, glm::vec3(-10.0f, 0.0f, 0.0f), 1.0f));
    }
}
