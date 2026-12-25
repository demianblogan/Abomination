#include "Gameplay/Letters/Letters.h"

#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    TEST(Letters, NoHintBeforeALetterIsFound)
    {
        EXPECT_FLOAT_EQ(CalculateLetterHintOpacity(Letters{}), 0.0f);
    }

    TEST(Letters, TheHintComesStaysAndGoes)
    {
        Letters letters;
        FindLetter(letters);
        EXPECT_FLOAT_EQ(CalculateLetterHintOpacity(letters), 0.0f);
        UpdateLetterHint(letters, 0.2f);
        EXPECT_NEAR(CalculateLetterHintOpacity(letters), 0.5f, 0.001f);
        UpdateLetterHint(letters, 1.8f);
        EXPECT_FLOAT_EQ(CalculateLetterHintOpacity(letters), 1.0f);
        UpdateLetterHint(letters, 1.6f);
        EXPECT_NEAR(CalculateLetterHintOpacity(letters), 0.5f, 0.001f);
        UpdateLetterHint(letters, 10.0f);
        EXPECT_FLOAT_EQ(CalculateLetterHintOpacity(letters), 0.0f);
    }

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
        UpdateLetterHint(letters, 1.0f);
        EXPECT_FLOAT_EQ(CalculateLetterHintOpacity(letters), 1.0f);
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
        EXPECT_FLOAT_EQ(CalculateLetterHintOpacity(letters), 0.0f);
    }

    TEST(Letters, AnotherLetterBeginsTheHintAgain)
    {
        Letters letters;
        FindLetter(letters);
        UpdateLetterHint(letters, 3.7f);
        FindLetter(letters);
        UpdateLetterHint(letters, 1.0f);
        EXPECT_FLOAT_EQ(CalculateLetterHintOpacity(letters), 1.0f);
        HideLetterHint(letters);
        EXPECT_FLOAT_EQ(CalculateLetterHintOpacity(letters), 0.0f);
    }
}
