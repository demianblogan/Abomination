#include "Renderer/AmbientOcclusion.h"

#include <gtest/gtest.h>

namespace Abomination::Renderer
{
    TEST(AmbientOcclusion, HasHalfThePixelsOfTheSceneEachWayRoundedUp)
    {
        // 1920 x 1080: 960 x 540. An odd size rounds up, so the last pixel of the scene still has its own texel.
        EXPECT_EQ(CalculateAmbientOcclusionSize(1920), 960);
        EXPECT_EQ(CalculateAmbientOcclusionSize(1080), 540);
        EXPECT_EQ(CalculateAmbientOcclusionSize(1441), 721);
        EXPECT_EQ(CalculateAmbientOcclusionSize(1), 1);
    }
}
