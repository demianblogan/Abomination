#include "World/MapParser.h"

#include <gtest/gtest.h>

#include <format>
#include <string>
#include <string_view>

namespace Abomination::World
{
    namespace
    {
        // A small map in the format TrenchBroom writes: the world with one brush of two faces (a real brush has at
        // least four, but the parser does not check geometry), and a player start. The second face continues on the next
        // line: tokens are separated by any spaces or line breaks.
        constexpr std::string_view SmallMap = R"(// Game: Abomination
// Format: Valve
// entity 0
{
"mapversion" "220"
"classname" "worldspawn"
// brush 0
{
( 48 64 240 ) ( 48 -448 240 ) ( 48 64 -16 ) Crate [ 0 1 0 0 ] [ 0 0 -1 0 ] 270 1 1
( -301.25483399593907 -256 128 ) ( -320 -274.74516600406093 64 ) ( 0 0 0 )
Wall [ -0.7071 -0.7071 0 -7.76 ] [ 0 0 -1 8 ] 0 0.5 2
}
}
// entity 1
{
"classname" "info_player_start"
"origin" "-48 -176 88"
"angle" "180"
}
)";
    }

    TEST(MapParser, ReadsEntitiesAndProperties)
    {
        const std::expected<MapData, std::string> map = ParseMap(SmallMap);

        ASSERT_TRUE(map.has_value()) << map.error();
        ASSERT_EQ(map->entities.size(), 2u);

        const MapEntity& world = map->entities[0];
        ASSERT_NE(FindProperty(world, "classname"), nullptr);
        EXPECT_EQ(*FindProperty(world, "classname"), "worldspawn");
        EXPECT_EQ(*FindProperty(world, "mapversion"), "220");

        const MapEntity& playerStart = map->entities[1];
        EXPECT_EQ(*FindProperty(playerStart, "classname"), "info_player_start");
        EXPECT_EQ(*FindProperty(playerStart, "origin"), "-48 -176 88");
        EXPECT_TRUE(playerStart.brushes.empty());
        EXPECT_EQ(FindProperty(playerStart, "target"), nullptr);
    }

    TEST(MapParser, ReadsFacesOfBrushes)
    {
        const std::expected<MapData, std::string> map = ParseMap(SmallMap);
        ASSERT_TRUE(map.has_value()) << map.error();
        ASSERT_EQ(map->entities[0].brushes.size(), 1u);

        const MapBrush& brush = map->entities[0].brushes[0];
        ASSERT_EQ(brush.faces.size(), 2u);

        const MapFace& first = brush.faces[0];
        EXPECT_EQ(first.points[0], glm::dvec3(48.0, 64.0, 240.0));
        EXPECT_EQ(first.points[1], glm::dvec3(48.0, -448.0, 240.0));
        EXPECT_EQ(first.points[2], glm::dvec3(48.0, 64.0, -16.0));
        EXPECT_EQ(first.textureName, "Crate");
        EXPECT_EQ(first.textureUAxis, glm::dvec3(0.0, 1.0, 0.0));
        EXPECT_EQ(first.textureVAxis, glm::dvec3(0.0, 0.0, -1.0));
        EXPECT_DOUBLE_EQ(first.textureRotation, 270.0);
    }

    TEST(MapParser, KeepsFullPrecisionOfNumbers)
    {
        const std::expected<MapData, std::string> map = ParseMap(SmallMap);
        ASSERT_TRUE(map.has_value()) << map.error();

        const MapFace& second = map->entities[0].brushes[0].faces[1];
        EXPECT_DOUBLE_EQ(second.points[0].x, -301.25483399593907);
        EXPECT_DOUBLE_EQ(second.points[1].y, -274.74516600406093);
        EXPECT_EQ(second.textureName, "Wall");
        EXPECT_DOUBLE_EQ(second.textureOffsetU, -7.76);
        EXPECT_DOUBLE_EQ(second.textureOffsetV, 8.0);
        EXPECT_DOUBLE_EQ(second.textureScaleU, 0.5);
        EXPECT_DOUBLE_EQ(second.textureScaleV, 2.0);
    }

    TEST(MapParser, EmptyTextGivesEmptyMap)
    {
        const std::expected<MapData, std::string> map = ParseMap("// only a comment\n");

        ASSERT_TRUE(map.has_value());
        EXPECT_TRUE(map->entities.empty());
    }

    TEST(MapParser, ReportsLineOfMistake)
    {
        // Line 3: the first point is missing its closing bracket.
        const std::expected<MapData, std::string> map =
            ParseMap("{\n{\n( 0 0 0  ( 1 0 0 ) ( 0 1 0 ) Crate [ 1 0 0 0 ] [ 0 1 0 0 ] 0 1 1\n}\n}\n");

        ASSERT_FALSE(map.has_value());
        EXPECT_EQ(map.error(), "Line 3: expected ')' but found '('");
    }

    TEST(MapParser, ReportsUnclosedEntity)
    {
        const std::expected<MapData, std::string> map = ParseMap("{\n\"classname\" \"worldspawn\"\n");

        ASSERT_FALSE(map.has_value());
        EXPECT_EQ(map.error(), "Line 3: the entity is not closed with '}'");
    }

    TEST(MapParser, ReportsTheFirstOfTwoMistakes)
    {
        // A broken number in the brush on line 3, then a property without a value on line 5. The brushes are read after
        // the properties (on all cores), but the mistake earlier in the file is the one reported.
        const std::expected<MapData, std::string> map = ParseMap(
            "{\n{\n( 0 0 zero ) ( 1 0 0 ) ( 0 1 0 ) Crate [ 1 0 0 0 ] [ 0 1 0 0 ] 0 1 1\n}\n\"classname\"\n}\n");

        ASSERT_FALSE(map.has_value());
        EXPECT_EQ(map.error(), "Line 3: expected a number but found 'zero'");
    }

    TEST(MapParser, ManyBrushesKeepTheirOrderAndLines)
    {
        // 300 brushes of one face each, the texture named by the number of the brush, a comment with braces before each
        // ("// } {" must not end or open a block), and a broken brush last, on the line after them all.
        std::string text = "{\n\"classname\" \"worldspawn\"\n";
        constexpr int BrushCount = 300;
        for (int brush = 0; brush < BrushCount; ++brush)
            text += std::format("// }} {{ brush {}\n{{\n( 0 0 0 ) ( 1 0 0 ) ( 0 1 0 ) T{} [ 1 0 0 0 ] [ 0 1 0 0 ] 0 1 1\n}}\n",
                                brush, brush);
        const std::expected<MapData, std::string> map = ParseMap(text + "}\n");
        ASSERT_TRUE(map.has_value()) << map.error();
        ASSERT_EQ(map->entities[0].brushes.size(), static_cast<std::size_t>(BrushCount));
        for (int brush = 0; brush < BrushCount; ++brush)
            EXPECT_EQ(map->entities[0].brushes[brush].faces[0].textureName, std::format("T{}", brush));

        // Two lines before the brushes, four for each: the broken one starts on line 2 + 4 * 300 + 1, its face one later.
        const std::expected<MapData, std::string> broken =
            ParseMap(text + "{\n( 0 0 ) ( 1 0 0 ) ( 0 1 0 ) T [ 1 0 0 0 ] [ 0 1 0 0 ] 0 1 1\n}\n}\n");
        ASSERT_FALSE(broken.has_value());
        EXPECT_EQ(broken.error(), "Line 1204: expected a number but found ')'");
    }

    TEST(MapParser, RejectsOldQuakeFormat)
    {
        // The original Quake format writes offsets, rotation and scale as plain numbers, without texture axes.
        const std::expected<MapData, std::string> map =
            ParseMap("{\n{\n( 0 0 0 ) ( 1 0 0 ) ( 0 1 0 ) Crate 0 0 0 1 1\n}\n}\n");

        ASSERT_FALSE(map.has_value());
        EXPECT_EQ(map.error(), "Line 3: expected '[' (the map must be saved in the Valve 220 format) but found '0'");
    }

    TEST(MapParser, ReportsBrokenNumber)
    {
        const std::expected<MapData, std::string> map =
            ParseMap("{\n{\n( 0 0 zero ) ( 1 0 0 ) ( 0 1 0 ) Crate [ 1 0 0 0 ] [ 0 1 0 0 ] 0 1 1\n}\n}\n");

        ASSERT_FALSE(map.has_value());
        EXPECT_EQ(map.error(), "Line 3: expected a number but found 'zero'");
    }

    TEST(MapParser, LayersAndGroupsBelongToTheWorld)
    {
        // A layer of TrenchBroom is a func_group entity; its brushes are part of the world.
        constexpr std::string_view LayeredMap = R"(// entity 0
{
"classname" "worldspawn"
"sky" "Episode1"
// brush 0
{
( 0 0 0 ) ( 0 1 0 ) ( 0 0 1 ) Wall [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
}
}
// entity 1
{
"classname" "func_group"
"_tb_type" "_tb_layer"
"_tb_name" "Chapel shell"
// brush 0
{
( 64 0 0 ) ( 64 1 0 ) ( 64 0 1 ) Roof [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
}
}
)";
        const std::expected<MapData, std::string> map = ParseMap(LayeredMap);
        ASSERT_TRUE(map.has_value());

        const std::optional<MapEntity> world = GatherWorld(*map);
        ASSERT_TRUE(world.has_value());
        ASSERT_EQ(world->brushes.size(), 2u);
        EXPECT_EQ(world->brushes[1].faces[0].textureName, "Roof");
        EXPECT_EQ(*FindProperty(*world, "sky"), "Episode1");

        EXPECT_FALSE(GatherWorld(MapData{}).has_value());
    }

    TEST(MapParser, TheLightmapScaleOfAGroupGoesToItsBrushes)
    {
        // The ground of the town: its luxels 8 times further apart. A scale below 1 is taken as 1.
        constexpr std::string_view ScaledMap = R"({
"classname" "worldspawn"
{
( 0 0 0 ) ( 0 1 0 ) ( 0 0 1 ) Wall [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
}
}
{
"classname" "func_group"
"_lightmap_scale" "8"
{
( 64 0 0 ) ( 64 1 0 ) ( 64 0 1 ) Mud [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
}
}
{
"classname" "func_group"
"_lightmap_scale" "0.5"
{
( 128 0 0 ) ( 128 1 0 ) ( 128 0 1 ) Mud [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
}
}
)";
        const std::expected<MapData, std::string> map = ParseMap(ScaledMap);
        ASSERT_TRUE(map.has_value());
        const std::optional<MapEntity> world = GatherWorld(*map);
        ASSERT_TRUE(world.has_value());
        ASSERT_EQ(world->brushes.size(), 3u);
        EXPECT_DOUBLE_EQ(world->brushes[0].lightmapScale, 1.0);
        EXPECT_DOUBLE_EQ(world->brushes[1].lightmapScale, 8.0);
        EXPECT_DOUBLE_EQ(world->brushes[2].lightmapScale, 1.0);
    }
}
