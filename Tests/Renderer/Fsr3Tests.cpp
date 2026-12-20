#include "Renderer/Fsr3.h"
#include "Renderer/TemporalAntiAliasing.h"

#include <glm/gtc/matrix_transform.hpp>
#include <gtest/gtest.h>

#include <cmath>

namespace Abomination::Renderer
{
    // These helpers need no OpenGL context.

    TEST(Fsr3, JitterHasEightPhasesAtTheSameSizeAndMoreWhenUpscaling)
    {
        EXPECT_EQ(Fsr3::CalculateJitterPhaseCount(1920, 1920), 8);
        // 8 * 1.5^2 (QUALITY) and 8 * 2^2 (PERFORMANCE).
        EXPECT_EQ(Fsr3::CalculateJitterPhaseCount(1280, 1920), 18);
        EXPECT_EQ(Fsr3::CalculateJitterPhaseCount(960, 1920), 32);
    }

    TEST(Fsr3, JitterOfEightPhasesIsThatOfTemporalAntiAliasing)
    {
        for (std::uint32_t frame = 0; frame < 20; ++frame)
        {
            const glm::vec2 fsr = Fsr3::CalculateJitter(frame, 8);
            const glm::vec2 taa = TemporalAntiAliasing::CalculateJitter(frame);
            EXPECT_FLOAT_EQ(fsr.x, taa.x);
            EXPECT_FLOAT_EQ(fsr.y, taa.y);
        }
    }

    TEST(Fsr3, MipBiasIsOneLevelFinerThanTheRatio)
    {
        EXPECT_FLOAT_EQ(Fsr3::CalculateMipBias(1920, 1920), -1.0f);
        EXPECT_FLOAT_EQ(Fsr3::CalculateMipBias(960, 1920), -2.0f);
        EXPECT_FLOAT_EQ(Fsr3::CalculateMipBias(640, 1920), std::log2(1.0f / 3.0f) - 1.0f);
    }

    TEST(Fsr3, DeviceDepthTurnsBackIntoTheDistance)
    {
        constexpr float Near = 0.1f;
        constexpr float Far = 200.0f;
        const glm::mat4 projection = glm::perspective(1.2f, 16.0f / 9.0f, Near, Far);
        const glm::vec4 factors = Fsr3::CalculateDeviceToViewDepth(Near, Far, 1.2f, 16.0f / 9.0f);

        for (const float distance : {0.1f, 1.0f, 7.5f, 50.0f, 200.0f})
        {
            // The depth OpenGL writes: the depth of the screen (-1..1) moved into the depth range 0..1.
            const glm::vec4 clip = projection * glm::vec4(0.0f, 0.0f, -distance, 1.0f);
            const float depth = clip.z / clip.w * 0.5f + 0.5f;
            EXPECT_NEAR(factors.y / (depth - factors.x), distance, distance * 1e-3f);
        }
        // From -1..1 of the screen to view space at the distance 1: the inverse of the scale of the projection.
        EXPECT_FLOAT_EQ(factors.z, 1.0f / projection[0][0]);
        EXPECT_FLOAT_EQ(factors.w, 1.0f / projection[1][1]);
    }
}
