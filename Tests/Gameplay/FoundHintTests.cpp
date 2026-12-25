#include "Gameplay/FoundHint.h"

#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    TEST(FoundHint, NoneBeforeSomethingIsFound)
    {
        EXPECT_FLOAT_EQ(CalculateHintOpacity(FoundHint{}), 0.0f);
    }

    TEST(FoundHint, ComesStaysAndGoes)
    {
        FoundHint hint;
        BeginHint(hint);
        EXPECT_FLOAT_EQ(CalculateHintOpacity(hint), 0.0f);
        UpdateHint(hint, 0.2f);
        EXPECT_NEAR(CalculateHintOpacity(hint), 0.5f, 0.001f);
        UpdateHint(hint, 1.8f);
        EXPECT_FLOAT_EQ(CalculateHintOpacity(hint), 1.0f);
        UpdateHint(hint, 1.6f);
        EXPECT_NEAR(CalculateHintOpacity(hint), 0.5f, 0.001f);
        UpdateHint(hint, 10.0f);
        EXPECT_FLOAT_EQ(CalculateHintOpacity(hint), 0.0f);
    }

    TEST(FoundHint, BeginsAgainAndIsHiddenAtOnce)
    {
        FoundHint hint;
        BeginHint(hint);
        UpdateHint(hint, 3.7f);
        BeginHint(hint);
        UpdateHint(hint, 1.0f);
        EXPECT_FLOAT_EQ(CalculateHintOpacity(hint), 1.0f);
        HideHint(hint);
        EXPECT_FLOAT_EQ(CalculateHintOpacity(hint), 0.0f);
    }
}
