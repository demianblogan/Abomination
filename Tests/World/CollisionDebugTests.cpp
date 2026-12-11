#include "World/CollisionDebug.h"
#include "World/MapParser.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

namespace Abomination::World
{
    namespace
    {
        // A cube of 2 meters: in the game x from 0 to 2, y from 0 to 2, z from -2 to 0.
        constexpr std::string_view CubeMap = R"({
"classname" "worldspawn"
{
( 0 0 64 ) ( 0 0 0 ) ( 0 64 0 ) Crate [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 64 64 0 ) ( 64 0 0 ) ( 64 0 64 ) Crate [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 64 0 0 ) ( 0 0 0 ) ( 0 0 64 ) Crate [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 0 64 64 ) ( 0 64 0 ) ( 64 64 0 ) Crate [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 0 64 0 ) ( 0 0 0 ) ( 64 0 0 ) Crate [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
( 64 0 64 ) ( 0 0 64 ) ( 0 64 64 ) Crate [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
}
}
)";

        std::vector<CollisionBrush> BuildCube()
        {
            const std::expected<MapData, std::string> map = ParseMap(CubeMap);
            EXPECT_TRUE(map.has_value());

            return BuildCollisionBrushes(map.value().entities.at(0), BrushSelection::All);
        }
    }

    TEST(CollisionDebug, NothingEnabledAddsNoLines)
    {
        Renderer::DebugLines lines;

        AddCollisionDebugLines(BuildCube(), {}, lines);

        EXPECT_EQ(lines.GetLineCount(), 0u);
    }

    TEST(CollisionDebug, BrushBoundsAreOneBoxPerBrush)
    {
        Renderer::DebugLines lines;

        const CollisionDebugSettings settings{.areColliderBoundsVisible = true};
        AddCollisionDebugLines(BuildCube(), settings, lines);

        EXPECT_EQ(lines.GetLineCount(), 12u);
    }
}
