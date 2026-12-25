#include "Gameplay/Letters/Letters.h"

#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    TEST(Letters, ALetterFoundStaysFoundInTheNextLevels)
    {
        Letters letters;
        ReachStoryLevel(letters, StoryLevel{.episode = 0, .level = 1});
        EXPECT_TRUE(letters.records[0][1].isLevelReached);
        EXPECT_FALSE(letters.records[0][1].isFound);
        FindLetter(letters);
        ReachStoryLevel(letters, StoryLevel{.episode = 0, .level = 2});
        EXPECT_TRUE(letters.records[0][1].isFound);
        EXPECT_FALSE(letters.records[0][2].isFound);
        EXPECT_FALSE(letters.records[0][0].isLevelReached);
    }

    TEST(Letters, ALetterOutsideTheStoryIsOnlyToldOf)
    {
        Letters letters;
        ReachStoryLevel(letters, std::nullopt);
        FindLetter(letters);
        UpdateHint(letters.hint, 1.0f);
        EXPECT_FLOAT_EQ(CalculateHintOpacity(letters.hint), 1.0f);
        for (const auto& episode : letters.records)
            for (const LetterRecord& record : episode)
                EXPECT_FALSE(record.isFound);
    }

    TEST(Letters, ANewGameForgetsThem)
    {
        Letters letters;
        ReachStoryLevel(letters, StoryLevel{});
        FindLetter(letters);
        ForgetLetters(letters);
        EXPECT_FALSE(letters.records[0][0].isFound);
        EXPECT_FALSE(letters.records[0][0].isLevelReached);
        EXPECT_FLOAT_EQ(CalculateHintOpacity(letters.hint), 0.0f);
    }
}
