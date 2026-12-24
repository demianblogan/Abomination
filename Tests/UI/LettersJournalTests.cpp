#include "UI/LettersJournal.h"

#include <gtest/gtest.h>

#include <initializer_list>
#include <optional>

namespace Abomination::UI
{
    namespace
    {
        // A journal with these letters found. The letters by their numbers:
        //    0  1  2  3
        //    4  5  6  7
        //    8  9 10 11
        //   12 13 14 15
        Journal MakeJournal(std::initializer_list<int> found)
        {
            Journal journal;
            for (const int letter : found)
                journal[static_cast<std::size_t>(letter / 4)].letters[static_cast<std::size_t>(letter % 4)].isFound = true;
            return journal;
        }
    }

    TEST(LettersJournal, NothingFoundLeavesOnlyBack)
    {
        const Journal journal;
        EXPECT_EQ(StepDownJournal(journal, std::nullopt, 1), std::nullopt);
        EXPECT_EQ(StepDownJournal(journal, std::nullopt, -1), std::nullopt);
        EXPECT_EQ(StepAcrossJournal(journal, std::nullopt, 1), std::nullopt);
    }

    TEST(LettersJournal, UpAndDownGoThroughTheRowsAndBack)
    {
        const Journal journal = MakeJournal({0, 1, 2, 4, 14});
        EXPECT_EQ(StepDownJournal(journal, 2, 1), 4);
        // The row without letters is passed over.
        EXPECT_EQ(StepDownJournal(journal, 4, 1), 14);
        EXPECT_EQ(StepDownJournal(journal, 14, 1), std::nullopt);
        EXPECT_EQ(StepDownJournal(journal, std::nullopt, 1), 0);
        EXPECT_EQ(StepDownJournal(journal, std::nullopt, -1), 14);
        EXPECT_EQ(StepDownJournal(journal, 0, -1), std::nullopt);
        // The nearest of the row: from the third column up to the first, the only one there.
        EXPECT_EQ(StepDownJournal(journal, 14, -1), 4);
    }

    TEST(LettersJournal, LeftAndRightStayInTheRow)
    {
        const Journal journal = MakeJournal({0, 2, 3, 5});
        EXPECT_EQ(StepAcrossJournal(journal, 0, 1), 2);
        EXPECT_EQ(StepAcrossJournal(journal, 3, 1), 0);
        EXPECT_EQ(StepAcrossJournal(journal, 0, -1), 3);
        EXPECT_EQ(StepAcrossJournal(journal, 5, 1), 5);
    }
}
