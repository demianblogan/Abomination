#include "Renderer/ObjectMotion.h"

#include <glm/gtc/matrix_transform.hpp>
#include <gtest/gtest.h>

#include <array>

namespace Abomination::Renderer
{
    namespace
    {
        glm::mat4 At(float x)
        {
            return glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.0f, 0.0f));
        }
    }

    TEST(ObjectMotion, NewObjectDidNotMove)
    {
        ObjectMotion motion;
        motion.BeginFrame(0.0f);

        EXPECT_EQ(motion.Track(entt::entity{1}, At(5.0f)).placement, At(5.0f));
    }

    TEST(ObjectMotion, PreviousIsWhereItWasDrawnTheFrameBefore)
    {
        ObjectMotion motion;
        motion.BeginFrame(0.0f);
        (void)motion.Track(entt::entity{1}, At(1.0f));
        motion.BeginFrame(0.1f);

        EXPECT_EQ(motion.Track(entt::entity{1}, At(2.0f)).placement, At(1.0f));
        // A second pass in the same frame gets the same answer.
        EXPECT_EQ(motion.Track(entt::entity{1}, At(2.0f)).placement, At(1.0f));
    }

    TEST(ObjectMotion, JointsOfTheFrameBeforeComeBack)
    {
        ObjectMotion motion;
        const std::array<glm::mat4, 2> before{At(1.0f), At(2.0f)};
        const std::array<glm::mat4, 2> now{At(3.0f), At(4.0f)};
        motion.BeginFrame(0.0f);
        (void)motion.Track(entt::entity{1}, glm::mat4(1.0f), before);
        motion.BeginFrame(0.1f);

        const ObjectMotion::Previous previous = motion.Track(entt::entity{1}, glm::mat4(1.0f), now);

        ASSERT_EQ(previous.joints.size(), 2u);
        EXPECT_EQ(previous.joints[1], At(2.0f));
    }

    TEST(ObjectMotion, ObjectNotDrawnForAFrameIsForgotten)
    {
        ObjectMotion motion;
        motion.BeginFrame(0.0f);
        (void)motion.Track(entt::entity{1}, At(1.0f));
        motion.BeginFrame(0.1f);
        motion.BeginFrame(0.2f);

        EXPECT_EQ(motion.GetTrackedCount(), 0u);
        motion.BeginFrame(0.3f);
        EXPECT_EQ(motion.Track(entt::entity{1}, At(7.0f)).placement, At(7.0f));
    }

    TEST(ObjectMotion, WindTimeOfTheFrameBefore)
    {
        ObjectMotion motion;
        motion.BeginFrame(4.0f);
        EXPECT_FLOAT_EQ(motion.GetPreviousWindTime(), 4.0f);
        motion.BeginFrame(4.5f);
        EXPECT_FLOAT_EQ(motion.GetPreviousWindTime(), 4.0f);
    }
}
