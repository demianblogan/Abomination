#include "Renderer/ModelOutline.h"

#include <gtest/gtest.h>

namespace Abomination::Renderer
{
    TEST(ModelOutline, IsAsWideOnEveryScreen)
    {
        // The same part of the height of the screen, whatever its resolution.
        EXPECT_FLOAT_EQ(CalculateModelOutlineWidth(3.0f, 1080.0f), ModelOutlineWidth);
        EXPECT_FLOAT_EQ(CalculateModelOutlineWidth(3.0f, 2160.0f), 2.0f * ModelOutlineWidth);
    }

    TEST(ModelOutline, GetsThinnerFarAwayUntilItIsGone)
    {
        EXPECT_FLOAT_EQ(CalculateModelOutlineWidth(ModelOutlineThinningDistance, 1080.0f), ModelOutlineWidth);
        EXPECT_FLOAT_EQ(CalculateModelOutlineWidth(30.0f, 1080.0f), ModelOutlineWidth / 2.0f);
        EXPECT_FLOAT_EQ(CalculateModelOutlineWidth(ModelOutlineLongestDistance, 1080.0f), 0.0f);
        EXPECT_FLOAT_EQ(CalculateModelOutlineWidth(100.0f, 1080.0f), 0.0f);
    }
}
