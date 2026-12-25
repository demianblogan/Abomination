#include "UI/LetterText.h"

#include "Core/Files/FileSystem.h"
#include "World/Episode.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

namespace Abomination::UI
{
    TEST(LetterText, AnEmptyLinePartsTwoParagraphs)
    {
        EXPECT_EQ(FormatLetterText("One.\n\nTwo.\n"), "<p>One.</p><p>Two.</p>");
        EXPECT_EQ(FormatLetterText("One.\r\n\r\n\r\nTwo."), "<p>One.</p><p>Two.</p>");
    }

    TEST(LetterText, ALineEndInsideAParagraphIsASpace)
    {
        EXPECT_EQ(FormatLetterText("One\r\nand two."), "<p>One and two.</p>");
    }

    TEST(LetterText, SignsOfTheMarkupAreText)
    {
        EXPECT_EQ(FormatLetterText("<b> & me"), "<p>&lt;b&gt; &amp; me</p>");
    }

    TEST(LetterText, NothingWrittenIsNothingShown)
    {
        EXPECT_EQ(FormatLetterText(""), "");
        EXPECT_EQ(FormatLetterText("\r\n\r\n"), "");
    }

    // Every letter an episode of the game names is there and has something written in it.
    TEST(LetterText, TheLettersOfTheEpisodesAreThere)
    {
        const std::filesystem::path assets = ABOMINATION_TEST_ASSETS_DIRECTORY;
        std::vector<std::string> errors;
        const std::vector<World::Episode> episodes = World::LoadEpisodes(assets / "Episodes", errors);
        EXPECT_TRUE(errors.empty());

        int letterCount = 0;
        for (const World::Episode& episode : episodes)
            for (const std::string& path : episode.letterPaths)
            {
                const auto text = Core::ReadTextFile(assets / path);
                ASSERT_TRUE(text.has_value()) << text.error();
                EXPECT_FALSE(FormatLetterText(*text).empty()) << path;
                ++letterCount;
            }
        EXPECT_GT(letterCount, 0);
    }
}
