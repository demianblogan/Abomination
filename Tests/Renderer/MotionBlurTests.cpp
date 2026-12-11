#include "Renderer/MotionBlur.h"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/matrix.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace Abomination::Renderer
{
    namespace
    {
        const glm::mat4 Projection = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 100.0f);
    }

    TEST(MotionBlur, StillCameraMovesNothing)
    {
        const glm::mat4 viewProjection = Projection * glm::translate(glm::mat4(1.0f), glm::vec3(3.0f, -1.0f, 2.0f));
        const glm::vec2 previous =
            MotionBlur::CalculatePreviousCoordinates(viewProjection * glm::inverse(viewProjection), {0.3f, 0.7f}, 0.9f);
        EXPECT_NEAR(previous.x, 0.3f, 1e-5f);
        EXPECT_NEAR(previous.y, 0.7f, 1e-5f);
    }

    TEST(MotionBlur, TurningMovesTheSkyAcrossTheScreen)
    {
        // The camera turned left by a little since the last frame: the middle of the sky (depth 1) was to the left of the
        // middle then, and far things move the same as near ones.
        const glm::mat4 previousViewProjection = Projection;
        const glm::mat4 viewProjection =
            Projection * glm::rotate(glm::mat4(1.0f), glm::radians(-5.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        const glm::mat4 currentToPrevious = previousViewProjection * glm::inverse(viewProjection);

        const glm::vec2 sky = MotionBlur::CalculatePreviousCoordinates(currentToPrevious, {0.5f, 0.5f}, 1.0f);
        const glm::vec2 near = MotionBlur::CalculatePreviousCoordinates(currentToPrevious, {0.5f, 0.5f}, 0.5f);

        // A 90 degree view is 2 * tan(45) = 2 wide at a distance of 1: 5 degrees from the middle is tan(5) / 2 of it.
        EXPECT_NEAR(sky.x, 0.5f - std::tan(glm::radians(5.0f)) / 2.0f, 1e-3f);
        EXPECT_NEAR(sky.y, 0.5f, 1e-4f);
        EXPECT_NEAR(near.x, sky.x, 1e-3f);
    }

    TEST(MotionBlur, RunningForwardMovesNearThingsMoreThanFarOnes)
    {
        // A step forward: a point off the middle was nearer the middle a frame ago, the nearer the point the more.
        const glm::mat4 previousViewProjection = Projection;
        const glm::mat4 viewProjection = Projection * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, 0.2f));
        const glm::mat4 currentToPrevious = previousViewProjection * glm::inverse(viewProjection);

        const glm::vec2 near = MotionBlur::CalculatePreviousCoordinates(currentToPrevious, {0.8f, 0.5f}, 0.95f);
        const glm::vec2 far = MotionBlur::CalculatePreviousCoordinates(currentToPrevious, {0.8f, 0.5f}, 0.999f);
        EXPECT_LT(near.x, far.x);
        EXPECT_LT(far.x, 0.8f);
    }
}
