#include "Gameplay/Letters/Letters.h"

#include <cstddef>

namespace Abomination::Gameplay
{
    void ReachStoryLevel(Letters& letters, std::optional<StoryLevel> level) noexcept
    {
        letters.currentLevel = level;
        if (level.has_value())
            letters.records[static_cast<std::size_t>(level->episode)][static_cast<std::size_t>(level->level)]
                .isLevelReached = true;
    }

    void ForgetLetters(Letters& letters) noexcept
    {
        letters = Letters();
    }

    void FindLetter(Letters& letters) noexcept
    {
        if (letters.currentLevel.has_value())
        {
            const StoryLevel& level = *letters.currentLevel;
            letters.records[static_cast<std::size_t>(level.episode)][static_cast<std::size_t>(level.level)].isFound = true;
        }
        BeginHint(letters.hint);
    }
}
