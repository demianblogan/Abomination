#include "Renderer/Animation/PosedBody.h"

#include <glm/ext/matrix_transform.hpp>
#include <gtest/gtest.h>

#include <array>
#include <vector>

namespace Abomination::Renderer
{
    namespace
    {
        // Two walls of a body, 1 m wide and high, facing each other across 0.4 m: at z = -5 and z = -5.4.
        const std::vector<glm::vec3> Positions = {
            {-0.5f, 0.0f, -5.0f}, {0.5f, 0.0f, -5.0f}, {0.0f, 1.0f, -5.0f},
            {-0.5f, 0.0f, -5.4f}, {0.5f, 0.0f, -5.4f}, {0.0f, 1.0f, -5.4f},
        };
        constexpr std::array<std::uint32_t, 6> Indices = {0, 1, 2, 3, 4, 5};
        constexpr glm::vec3 Forward(0.0f, 0.0f, -1.0f);
    }

    TEST(PosedBody, ShotGoesInAtTheNearSideAndOutAtTheFarOne)
    {
        const auto hit = FindBodyHit(Positions, Indices, {0.0f, 0.4f, 0.0f}, Forward, 0.0f);
        ASSERT_TRUE(hit.has_value());
        EXPECT_NEAR(hit->entry.z, -5.0f, 1e-4f);
        EXPECT_NEAR(hit->exit.z, -5.4f, 1e-4f);
        EXPECT_NEAR(hit->normal.z, 1.0f, 1e-4f) << "the skin faces the shooter";
    }

    TEST(PosedBody, ShotGrazesTheSkinButMissesThroughTheAirBesideIt)
    {
        EXPECT_FALSE(FindBodyHit(Positions, Indices, {0.6f, 0.0f, 0.0f}, Forward, 0.03f).has_value());
        const auto hit = FindBodyHit(Positions, Indices, {0.52f, 0.0f, 0.0f}, Forward, 0.03f);
        ASSERT_TRUE(hit.has_value());
        EXPECT_NEAR(hit->entry.x, 0.5f, 1e-4f);
        EXPECT_NEAR(hit->entry.y, 0.0f, 1e-4f);
        EXPECT_EQ(hit->entry, hit->exit);
        EXPECT_NEAR(glm::length(hit->normal), 1.0f, 1e-4f);
        EXPECT_FALSE(FindBodyHit({}, {}, glm::vec3(0.0f), Forward, 1.0f).has_value());
    }

    TEST(PosedBody, SkinFollowsItsJointsByTheirWeights)
    {
        MeshData mesh;
        mesh.vertices = {MeshVertex{.position = {1.0f, 0.0f, 0.0f}}, MeshVertex{.position = {2.0f, 0.0f, 0.0f}}};
        mesh.skin = {VertexSkin{.joints = {1, 0, 0, 0}, .weights = {1.0f, 0.0f, 0.0f, 0.0f}},
                     VertexSkin{.joints = {0, 1, 0, 0}, .weights = {0.5f, 0.5f, 0.0f, 0.0f}}};
        BodyMesh body;
        AddToBodyMesh(body, mesh);
        AddToBodyMesh(body, MeshData{.vertices = {MeshVertex{}}, .indices = {}, .skin = {}});
        ASSERT_EQ(body.positions.size(), 2u) << "a part without a skin adds nothing";

        // Joint 1 has moved 2 m up; the whole model stands 10 m to the right.
        const glm::mat4 still(1.0f);
        const std::array joints = {still, glm::translate(still, glm::vec3(0.0f, 2.0f, 0.0f))};
        const std::vector<glm::vec3> posed = PoseBody(body, joints, glm::translate(still, glm::vec3(10.0f, 0.0f, 0.0f)));
        EXPECT_NEAR(posed[0].x, 11.0f, 1e-5f);
        EXPECT_NEAR(posed[0].y, 2.0f, 1e-5f);
        EXPECT_NEAR(posed[1].y, 1.0f, 1e-5f) << "half of the way of joint 1";
    }
}
