#include "Gameplay/Enemies/LimpBody.h"
#include "Renderer/Animation/SkeletonPose.h"
#include "Renderer/Assets/GLTFLoader.h"
#include "World/CollisionBrush.h"
#include "World/CollisionTrace.h"

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        // The dog of the game standing at rest, 1.2 times bigger as it is drawn, its paws a meter over the floor at 0.
        class LimpBodyTests : public testing::Test
        {
        protected:
            void SetUp() override
            {
                const auto model =
                    Renderer::LoadGLTFFile(std::string(ABOMINATION_TEST_ASSETS_DIRECTORY) + "/Models/Enemies/Dog.glb");
                ASSERT_TRUE(model.has_value());
                ASSERT_TRUE(model->skeleton.has_value());
                m_skeleton = *model->skeleton;
                Renderer::CalculateJointMatrices(m_skeleton, Renderer::CreateRestPose(m_skeleton), m_joints);
                m_toWorld = glm::scale(glm::translate(glm::mat4(1.0f), {3.0f, 1.0f, -2.0f}), glm::vec3(1.2f));
            }

            [[nodiscard]] std::optional<LimpBody> Create(const glm::vec3& velocity = glm::vec3(0.0f)) const
            {
                return CreateLimpBody(GetDogLimpShape(), m_skeleton, m_joints, m_toWorld, velocity);
            }

            Renderer::SkeletonData m_skeleton;
            std::vector<glm::mat4> m_joints;
            glm::mat4 m_toWorld{1.0f};
        };
    }

    TEST_F(LimpBodyTests, ItStartsInThePoseItDiedIn)
    {
        const std::optional<LimpBody> body = Create();
        ASSERT_TRUE(body.has_value());
        std::vector<glm::mat4> joints;
        CalculateLimpJoints(*body, 1.0f, joints);
        ASSERT_EQ(joints.size(), m_joints.size());
        for (std::size_t joint = 0; joint < joints.size(); ++joint)
        {
            const glm::mat4 wished = m_toWorld * m_joints[joint];
            for (int column = 0; column < 4; ++column)
                EXPECT_LT(glm::distance(joints[joint][column], wished[column]), 1e-3f) << m_skeleton.joints[joint].name;
        }
    }

    TEST_F(LimpBodyTests, AStandingDogBreaksNoRule)
    {
        // The limits are made for this body: at rest it hardly moves to hold them.
        std::optional<LimpBody> body = Create();
        ASSERT_TRUE(body.has_value());
        const std::vector<Physics::RagdollPoint> before = body->ragdoll.points;
        Physics::RelaxRagdoll(body->ragdoll);
        for (std::size_t point = 0; point < before.size(); ++point)
            EXPECT_LT(glm::distance(before[point].position, body->ragdoll.points[point].position), 0.03f) << point;
    }

    TEST_F(LimpBodyTests, ItFallsLimpAndStaysWhole)
    {
        std::optional<LimpBody> body = Create({2.0f, 0.0f, 1.0f});
        ASSERT_TRUE(body.has_value());
        const std::vector<World::CollisionBrush> floor{
            World::CreateBoxCollisionBrush({0.0, -1.0, 0.0}, {50.0, 1.0, 50.0})};
        Physics::RelaxRagdoll(body->ragdoll);
        for (int tick = 0; tick < 600; ++tick)
            Physics::UpdateRagdoll(body->ragdoll, floor, {}, 25.0f, 1.0f / 60.0f);

        // Asleep on the floor, lying: nothing of it is as high as a standing dog.
        EXPECT_TRUE(body->ragdoll.isAsleep);
        for (const Physics::RagdollPoint& point : body->ragdoll.points)
        {
            EXPECT_GE(point.position.y, point.radius - 0.001f);
            EXPECT_LT(point.position.y, 0.55f);
        }

        // Every bone still begins where the one before it ends: a joint is as far from its parent as at the death.
        std::vector<glm::mat4> joints;
        CalculateLimpJoints(*body, 1.0f, joints);
        for (std::size_t joint = 0; joint < joints.size(); ++joint)
        {
            const std::optional<std::size_t> parent = m_skeleton.joints[joint].parent;
            if (!parent.has_value())
                continue;
            const float now = glm::distance(joints[joint][3], joints[*parent][3]);
            const float atDeath = glm::distance(body->jointsAtDeath[joint][3], body->jointsAtDeath[*parent][3]);
            if (atDeath < 2.0f)  // the nubs at the ends hang far away and hold no skin
                EXPECT_NEAR(now, atDeath, 0.06f) << m_skeleton.joints[joint].name;
        }
    }

    TEST_F(LimpBodyTests, AShotMeetsTheBodyNotTheAirAroundIt)
    {
        const std::optional<LimpBody> body = Create();
        ASSERT_TRUE(body.has_value());
        const glm::dvec3 withers(body->ragdoll.points[6].position);
        const glm::dvec3 down(0.0, -1.0, 0.0);
        const std::optional<double> hit = IntersectLimpBody(*body, withers + glm::dvec3(0.0, 5.0, 0.0), down, 100.0);
        ASSERT_TRUE(hit.has_value());
        EXPECT_NEAR(*hit, 4.87, 0.1);

        // Beside it, behind the start of the ray, and too far.
        EXPECT_FALSE(IntersectLimpBody(*body, withers + glm::dvec3(1.0, 5.0, 0.0), down, 100.0).has_value());
        EXPECT_FALSE(IntersectLimpBody(*body, withers + glm::dvec3(0.0, 5.0, 0.0), -down, 100.0).has_value());
        EXPECT_FALSE(IntersectLimpBody(*body, withers + glm::dvec3(0.0, 5.0, 0.0), down, 3.0).has_value());
    }

    TEST_F(LimpBodyTests, ItsJointsBendNoFartherThanTheyMay)
    {
        // Thrown by the head, by a leg, by the rump: however it falls, it lies with its joints within their limits (a few
        // degrees more where the floor presses on them).
        const std::vector<World::CollisionBrush> floor{World::CreateBoxCollisionBrush({0.0, -1.0, 0.0}, {50.0, 1.0, 50.0})};
        for (const std::size_t hit : {std::size_t{2}, std::size_t{9}, std::size_t{12}, std::size_t{19}})
        {
            std::optional<LimpBody> body = Create({3.0f, 1.0f, 0.0f});
            ASSERT_TRUE(body.has_value());
            Physics::PushRagdoll(body->ragdoll, body->ragdoll.points[hit].position, {8.0f, 3.0f, 4.0f}, 0.5f);
            for (int tick = 0; tick < 600 && !body->ragdoll.isAsleep; ++tick)
                Physics::UpdateRagdoll(body->ragdoll, floor, {}, 25.0f, 1.0f / 60.0f);
            for (std::size_t index = 1; index < body->ragdoll.pieces.size(); ++index)
            {
                const Physics::RagdollPiece& piece = body->ragdoll.pieces[index];
                const glm::vec2 swing = Physics::MeasurePieceSwing(body->ragdoll, index);
                const float slack = glm::radians(8.0f);
                EXPECT_LT(swing.x, piece.forward + slack) << "piece " << index << ", hit " << hit;
                EXPECT_GT(swing.x, -piece.backward - slack) << "piece " << index << ", hit " << hit;
                EXPECT_LT(swing.y, piece.right + slack) << "piece " << index << ", hit " << hit;
                EXPECT_GT(swing.y, -piece.left - slack) << "piece " << index << ", hit " << hit;
            }
        }
    }

    TEST_F(LimpBodyTests, ItComesToRestOnStepsAndAtAWall)
    {
        // Four steps down along X from the feet of the dog, and a wall behind them; thrown against it harder and harder.
        std::vector<World::CollisionBrush> brushes{World::CreateBoxCollisionBrush({0.0, -2.0, 0.0}, {50.0, 1.0, 50.0}),
                                                   World::CreateBoxCollisionBrush({7.0, 0.0, 0.0}, {0.2, 5.0, 50.0})};
        for (int step = 0; step < 4; ++step)
            brushes.push_back(World::CreateBoxCollisionBrush({-20.0 + 0.4 * step, -0.5 - 0.125 * step, 0.0},
                                                             {23.5, 0.5 - 0.125 * step, 50.0}));
        for (const float speed : {2.0f, 6.0f, 12.0f, 20.0f})
        {
            std::optional<LimpBody> body = Create({speed, 1.0f, 1.0f});
            ASSERT_TRUE(body.has_value());
            for (int tick = 0; tick < 660 && !body->ragdoll.isAsleep; ++tick)
                Physics::UpdateRagdoll(body->ragdoll, brushes, {}, 25.0f, 1.0f / 60.0f);
            EXPECT_TRUE(body->ragdoll.isAsleep) << speed;
            for (const Physics::RagdollPoint& point : body->ragdoll.points)
            {
                const glm::dvec3 place(point.position);
                EXPECT_FALSE(World::TraceBox(brushes, place, place, glm::dvec3(point.radius * 0.9)).startsInSolid) << speed;
                EXPECT_LT(point.position.x, 6.8f) << speed;
            }
            for (const Physics::RagdollStick& stick : body->ragdoll.sticks)
                EXPECT_LT(glm::distance(body->ragdoll.points[stick.first].position,
                                        body->ragdoll.points[stick.second].position), stick.longest * 1.12f) << speed;
        }
    }

    TEST_F(LimpBodyTests, AnotherSkeletonMakesNoBody)
    {
        Renderer::SkeletonData other;
        other.joints.push_back({.name = "Root"});
        const std::vector<glm::mat4> joints(1, glm::mat4(1.0f));
        EXPECT_FALSE(CreateLimpBody(GetDogLimpShape(), other, joints, glm::mat4(1.0f), {}).has_value());
    }
}
