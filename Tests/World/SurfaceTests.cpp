#include "World/Surface.h"

#include <gtest/gtest.h>

namespace Abomination::World
{
    // The surface comes from the start of the name of the texture, without its folder; anything else is stone.
    TEST(Surface, ComesFromTheNameOfTheTexture)
    {
        EXPECT_EQ(FindSurfaceOfTexture("Episode1/Wood_DarkBeams"), Surface::Wood);
        EXPECT_EQ(FindSurfaceOfTexture("Episode1/Wall_RottenPlanks"), Surface::Wood);
        EXPECT_EQ(FindSurfaceOfTexture("Episode1/Metal_RustyIron"), Surface::Metal);
        EXPECT_EQ(FindSurfaceOfTexture("Episode1/Floor_Mud"), Surface::Earth);
        EXPECT_EQ(FindSurfaceOfTexture("Episode1/Cloth_Sackcloth"), Surface::Cloth);
        EXPECT_EQ(FindSurfaceOfTexture("Episode1/Water"), Surface::Water);
        EXPECT_EQ(FindSurfaceOfTexture("Episode1/Puddle_B"), Surface::Water);
        EXPECT_EQ(FindSurfaceOfTexture("Episode1/Wall_WeatheredAshlar"), Surface::Stone);
        EXPECT_EQ(FindSurfaceOfTexture("Crate"), Surface::Stone) << "a name without a folder";
    }
}
