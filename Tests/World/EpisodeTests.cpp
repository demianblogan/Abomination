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

    TEST(Episode, ReadsTheNamesOfTheLevelsAndTheLoadingBar)
    {
        const auto episode = ParseEpisode("name = Purgatory\nlevels = Maps/Chapel.map, Maps/Crypt.map\n"
                                          "level_names = The Chapel, Crypt\nloading_bar = UI/Images/LoadingBarEpisode1.png\n");
        ASSERT_TRUE(episode.has_value()) << episode.error();
        ASSERT_EQ(episode->levelNames.size(), 2u);
        EXPECT_EQ(episode->levelNames[0], "The Chapel");
        EXPECT_EQ(episode->levelNames[1], "Crypt");
        EXPECT_EQ(episode->loadingBarPath, "UI/Images/LoadingBarEpisode1.png");
    }

    TEST(Episode, IsInTheStoryUnlessItSaysOtherwise)
    {
        EXPECT_TRUE(ParseEpisode("name = Purgatory\nlevels = Maps/Chapel.map\n")->isInStory);
        EXPECT_FALSE(ParseEpisode("name = Tests\nstory = false\nlevels = Maps/Test.map\n")->isInStory);
    }

    TEST(Episode, ReadsTheLettersOfTheLevels)
    {
        const auto episode = ParseEpisode("name = Purgatory\nlevels = Maps/Chapel.map, Maps/Crypt.map\n"
                                          "letters = Letters/Episode1Level1.txt\n");
        ASSERT_TRUE(episode.has_value()) << episode.error();
        EXPECT_EQ(episode->letterPaths, std::vector<std::string>{"Letters/Episode1Level1.txt"});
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
        // The one the episode gives it goes first.
        const Episode episode{.levelPaths = {"Maps/Chapel.map", "Maps/Crypt.map"}, .levelNames = {"Church Outskirts"}};
        EXPECT_EQ(GetLevelTitle(episode, 0), "Church Outskirts");
        EXPECT_EQ(GetLevelTitle(episode, 1), "Crypt");
    }
}
