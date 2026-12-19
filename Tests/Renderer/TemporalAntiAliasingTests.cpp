#include "Renderer/TemporalAntiAliasing.h"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/vec4.hpp>

#include <gtest/gtest.h>

namespace Abomination::Renderer
{
    TEST(TemporalAntiAliasing, JittersStayInsideThePixelAndRepeat)
    {
        glm::vec2 sum(0.0f);
        for (std::uint32_t frame = 0; frame < TemporalAntiAliasing::JitterCount; ++frame)
        {
            const glm::vec2 jitter = TemporalAntiAliasing::CalculateJitter(frame);
            EXPECT_GE(jitter.x, -0.5f);
            EXPECT_LT(jitter.x, 0.5f);
            EXPECT_GE(jitter.y, -0.5f);
            EXPECT_LT(jitter.y, 0.5f);
            sum += jitter;
        }
        // Spread round the middle of the pixel: their mean is near it.
        EXPECT_NEAR(sum.x / TemporalAntiAliasing::JitterCount, 0.0f, 0.07f);
        EXPECT_NEAR(sum.y / TemporalAntiAliasing::JitterCount, 0.0f, 0.07f);
        EXPECT_EQ(TemporalAntiAliasing::CalculateJitter(TemporalAntiAliasing::JitterCount),
                  TemporalAntiAliasing::CalculateJitter(0));
        // The first ones of the Halton sequence of 2 and 3: 1/2 and 1/3, less a half.
        EXPECT_FLOAT_EQ(TemporalAntiAliasing::CalculateJitter(0).x, 0.0f);
        EXPECT_FLOAT_EQ(TemporalAntiAliasing::CalculateJitter(0).y, 1.0f / 3.0f - 0.5f);
    }

    TEST(TemporalAntiAliasing, AStillCameraMovesNoFarPoint)
    {
        // The camera of the main menu: a far plane far away, a point near it.
        const glm::mat4 projection = glm::perspective(1.2f, 16.0f / 9.0f, 0.05f, 4000.0f);
        const glm::mat4 view = glm::lookAt(glm::vec3(12.3f, 4.5f, -7.8f), glm::vec3(40.0f, 9.0f, 30.0f), glm::vec3(0, 1, 0));
        const glm::mat4 viewProjection = projection * view;
        const glm::mat4 currentToPrevious = TemporalAntiAliasing::CalculateCurrentToPrevious(viewProjection, viewProjection);
        const glm::vec4 previous = currentToPrevious * glm::vec4(0.3f, -0.4f, 0.99995f * 2.0f - 1.0f, 1.0f);
        // Less than a hundredth of a pixel on a screen 2000 pixels across (the -1..1 is 2 wide).
        EXPECT_NEAR(previous.x / previous.w, 0.3f, 0.01f / 1000.0f);
        EXPECT_NEAR(previous.y / previous.w, -0.4f, 0.01f / 1000.0f);
    }

    TEST(TemporalAntiAliasing, AJitteredProjectionSlidesThePictureAlike)
    {
        const glm::mat4 projection = glm::perspective(1.2f, 16.0f / 9.0f, 0.1f, 100.0f);
        const glm::vec2 shift = TemporalAntiAliasing::ToScreenShift(glm::vec2(0.5f, -0.25f), 1600, 900);
        EXPECT_FLOAT_EQ(shift.x, 1.0f / 1600.0f);
        EXPECT_FLOAT_EQ(shift.y, -0.5f / 900.0f);

        const glm::mat4 jittered = TemporalAntiAliasing::JitterProjection(projection, shift);
        // A near point and a far one both move by the shift on the screen.
        for (const float distance : {1.0f, 50.0f})
        {
            const glm::vec4 point(0.3f, -0.2f, -distance, 1.0f);
            const glm::vec4 before = projection * point;
            const glm::vec4 after = jittered * point;
            EXPECT_NEAR(after.x / after.w - before.x / before.w, shift.x, 1e-6f);
            EXPECT_NEAR(after.y / after.w - before.y / before.w, shift.y, 1e-6f);
        }
    }
}
