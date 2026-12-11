#include "Platform/VSyncMode.h"

#include <gtest/gtest.h>

namespace Abomination::Platform
{
    // SDL_GL_SetSwapInterval takes these exact numbers: -1 asks the driver for adaptive V-Sync.
    TEST(VSyncMode, SwapIntervals)
    {
        EXPECT_EQ(GetSwapInterval(VSyncMode::Off), 0);
        EXPECT_EQ(GetSwapInterval(VSyncMode::On), 1);
        EXPECT_EQ(GetSwapInterval(VSyncMode::Adaptive), -1);
    }

    TEST(VSyncMode, Names)
    {
        EXPECT_EQ(GetVSyncModeName(VSyncMode::Off), "Off");
        EXPECT_EQ(GetVSyncModeName(VSyncMode::Adaptive), "Adaptive");
    }
}
