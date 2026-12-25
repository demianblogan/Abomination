#pragma once

#include "Gameplay/Letters/Letters.h"

#include <array>
#include <optional>
#include <string>

namespace Abomination::UI
{
    // What the journal of the letters shows (see LettersMenu). Names are empty until the player has got to the place: the
    // journal shows "..." then.
    struct JournalLetter
    {
        std::string levelName;
        // The text as its file has it; only a letter found can be opened.
        bool isFound = false;
        std::string text;
    };

    struct JournalEpisode
    {
        std::string name;
        std::array<JournalLetter, Gameplay::LevelsPerEpisode> letters;
    };

    using Journal = std::array<JournalEpisode, Gameplay::StoryEpisodeCount>;

    // The letters are counted in the order they are read: the row of the first episode, then of the second.
    inline constexpr int JournalLetterCount = Gameplay::StoryEpisodeCount * Gameplay::LevelsPerEpisode;
    [[nodiscard]] const JournalLetter& GetJournalLetter(const Journal& journal, int letter);

    // Where an arrow leads from a letter (empty: from BACK under them); empty: to BACK. Only letters found are stopped at.
    //   Down (1), up (-1): to the next row that has one, to the nearest of it; past the last row to BACK, and from BACK round
    //                      to the first row or the last.
    //   Right (1), left (-1): to the next one of the same row, round from its end to its beginning; BACK stays.
    [[nodiscard]] std::optional<int> StepDownJournal(const Journal& journal, std::optional<int> letter, int step);
    [[nodiscard]] std::optional<int> StepAcrossJournal(const Journal& journal, std::optional<int> letter, int step);
}
