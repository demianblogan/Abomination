#include "World/Episode.h"

#include <gtest/gtest.h>

namespace Abomination::World
{
    TEST(Episode, ReadsNameGradeAndLevelsInOrder)
    {
        const auto episode = ParseEpisode("# purgatory\nname = Purgatory\ncolor_grade = ColorGrades/Episode1.grade\n"
                                          "levels = Maps/Chapel.map,  Maps/Crypt.map\n");
        ASSERT_TRUE(episode.has_value()) << episode.error();
        EXPECT_EQ(episode->name, "Purgatory");
        EXPECT_EQ(episode->colorGradePath, "ColorGrades/Episode1.grade");
        ASSERT_EQ(episode->levelPaths.size(), 2u);
        EXPECT_EQ(episode->levelPaths[0], "Maps/Chapel.map");
        EXPECT_EQ(episode->levelPaths[1], "Maps/Crypt.map");
    }

    TEST(Episode, NeedsANameAndLevels)
    {
        EXPECT_TRUE(ParseEpisode("name = Tests\nlevels = Maps/Test.map\n").has_value());
        EXPECT_FALSE(ParseEpisode("levels = Maps/Test.map\n").has_value());
        EXPECT_FALSE(ParseEpisode("name = Tests\n").has_value());
        EXPECT_FALSE(ParseEpisode("name = Tests\nlevels = Maps/Test.map\nmusic = Dark.ogg\n").has_value());
    }

    TEST(Episode, LevelNameIsTheNameOfTheMap)
    {
        EXPECT_EQ(GetLevelName("Maps/Chapel.map"), "Chapel");
    }
}
