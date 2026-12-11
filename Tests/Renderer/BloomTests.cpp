#include "Renderer/Bloom.h"

#include <gtest/gtest.h>

namespace Abomination::Renderer
{
    TEST(Bloom, FullHDGetsAllLevels)
    {
        // 960 x 540, 480 x 270, ... 30 x 16: six levels, the last still 16 texels high.
        EXPECT_EQ(Bloom::CalculateLevelCount(1920, 1080), Bloom::MaxLevelCount);
    }

    TEST(Bloom, SmallSceneGetsFewerLevels)
    {
        // A scene 64 texels high: levels of 32, 16, 8; the next one (4) would be smaller than MinimumLevelSize.
        EXPECT_EQ(Bloom::CalculateLevelCount(640, 64), 3);
    }

    TEST(Bloom, TinySceneGetsNone)
    {
        // A minimized window: no level would have 8 texels on a side.
        EXPECT_EQ(Bloom::CalculateLevelCount(10, 10), 0);
        EXPECT_EQ(Bloom::CalculateLevelCount(0, 0), 0);
    }
}
