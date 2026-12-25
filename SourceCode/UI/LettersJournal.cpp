#include "UI/LettersJournal.h"

#include <cstdlib>

namespace Abomination::UI
{
    namespace
    {
        constexpr int ColumnCount = Gameplay::LevelsPerEpisode;
        constexpr int RowCount = Gameplay::StoryEpisodeCount;

        // The letter found of a row nearest to a column (the left one of two as near); empty if it has none.
        std::optional<int> FindNearestInRow(const Journal& journal, int row, int column)
        {
            std::optional<int> nearest;
            for (int other = 0; other < ColumnCount; ++other)
            {
                const int letter = row * ColumnCount + other;
                if (!GetJournalLetter(journal, letter).isFound)
                    continue;
                if (!nearest.has_value() || std::abs(other - column) < std::abs(*nearest % ColumnCount - column))
                    nearest = letter;
            }
            return nearest;
        }
    }

    const JournalLetter& GetJournalLetter(const Journal& journal, int letter)
    {
        return journal[static_cast<std::size_t>(letter / ColumnCount)]
            .letters[static_cast<std::size_t>(letter % ColumnCount)];
    }

    std::optional<int> StepDownJournal(const Journal& journal, std::optional<int> letter, int step)
    {
        // From BACK the rows are walked from the far end.
        int row = letter.has_value() ? *letter / ColumnCount : step > 0 ? -1 : RowCount;
        const int column = letter.has_value() ? *letter % ColumnCount : 0;
        for (row += step; row >= 0 && row < RowCount; row += step)
            if (const std::optional<int> found = FindNearestInRow(journal, row, column))
                return found;
        return std::nullopt;
    }

    std::optional<int> StepAcrossJournal(const Journal& journal, std::optional<int> letter, int step)
    {
        if (!letter.has_value())
            return std::nullopt;
        const int row = *letter / ColumnCount;
        int column = *letter % ColumnCount;
        for (int count = 0; count < ColumnCount; ++count)
        {
            column = (column + step + ColumnCount) % ColumnCount;
            if (GetJournalLetter(journal, row * ColumnCount + column).isFound)
                return row * ColumnCount + column;
        }
        return letter;
    }
}
