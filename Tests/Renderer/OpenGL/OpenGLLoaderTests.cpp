#include "Renderer/OpenGL/OpenGLLoader.h"

#include <gtest/gtest.h>

namespace Abomination::Renderer
{
    namespace
    {
        bool IsIntegrated(const char* GPUName, const char* vendor)
        {
            return IsIntegratedGPU(GraphicsDeviceInfo{.GPUName = GPUName, .vendor = vendor});
        }
    }

    // The names the drivers give (GL_RENDERER and GL_VENDOR): the cards built into processors are found, the cards of
    // their own are not.
    TEST(OpenGLLoader, FindsTheCardsBuiltIntoProcessors)
    {
        EXPECT_TRUE(IsIntegrated("Intel(R) UHD Graphics", "Intel"));
        EXPECT_TRUE(IsIntegrated("Intel(R) Iris(R) Xe Graphics", "Intel"));
        EXPECT_TRUE(IsIntegrated("Intel(R) Arc(TM) Graphics", "Intel"));
        EXPECT_TRUE(IsIntegrated("AMD Radeon(TM) Graphics", "ATI Technologies Inc."));
        EXPECT_TRUE(IsIntegrated("AMD Radeon 780M Graphics", "ATI Technologies Inc."));
        EXPECT_TRUE(IsIntegrated("AMD Radeon(TM) Vega 8 Graphics", "ATI Technologies Inc."));
    }

    TEST(OpenGLLoader, LeavesTheCardsOfTheirOwn)
    {
        EXPECT_FALSE(IsIntegrated("NVIDIA GeForce RTX 4060 Laptop GPU/PCIe/SSE2", "NVIDIA Corporation"));
        EXPECT_FALSE(IsIntegrated("Intel(R) Arc(TM) A770 Graphics", "Intel"));
        EXPECT_FALSE(IsIntegrated("Intel(R) Arc(TM) B580 Graphics", "Intel"));
        EXPECT_FALSE(IsIntegrated("AMD Radeon RX 7600", "ATI Technologies Inc."));
        EXPECT_FALSE(IsIntegrated("AMD Radeon RX 7900 XTX", "ATI Technologies Inc."));
    }
}
