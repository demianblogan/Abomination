#include "Gameplay/Letters/Letters.h"

#include <algorithm>

namespace Abomination::Gameplay
{
    namespace
    {
        // The hint fades in, stays and fades out (seconds).
        constexpr float HintFadeDuration = 0.4f;
        constexpr float HintStayDuration = 3.0f;
        constexpr float HintDuration = HintFadeDuration + HintStayDuration + HintFadeDuration;
    }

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
        letters.secondsSinceFound = 0.0f;
    }

    void UpdateLetterHint(Letters& letters, float deltaTime) noexcept
    {
        letters.secondsSinceFound = std::min(letters.secondsSinceFound + deltaTime, HintDuration);
    }

    void HideLetterHint(Letters& letters) noexcept
    {
        letters.secondsSinceFound = HintDuration;
    }

    float CalculateLetterHintOpacity(const Letters& letters) noexcept
    {
        // The nearer end of its time decides: rising from the beginning, falling to the end. Example: 0.1 s after the
        // letter was found 0.1 / 0.4 = a quarter, 0.1 s before the end a quarter again.
        const float time = letters.secondsSinceFound;
        return std::clamp(std::min(time, HintDuration - time) / HintFadeDuration, 0.0f, 1.0f);
    }
}
