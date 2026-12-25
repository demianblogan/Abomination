#include "Gameplay/FoundHint.h"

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

    void BeginHint(FoundHint& hint) noexcept
    {
        hint.secondsSinceFound = 0.0f;
    }

    void UpdateHint(FoundHint& hint, float deltaTime) noexcept
    {
        hint.secondsSinceFound = std::min(hint.secondsSinceFound + deltaTime, HintDuration);
    }

    void HideHint(FoundHint& hint) noexcept
    {
        hint.secondsSinceFound = HintDuration;
    }

    float CalculateHintOpacity(const FoundHint& hint) noexcept
    {
        // The nearer end of its time decides: rising from the beginning, falling to the end. Example: 0.1 s after
        // something was found 0.1 / 0.4 = a quarter, 0.1 s before the end a quarter again.
        const float time = hint.secondsSinceFound;
        return std::clamp(std::min(time, HintDuration - time) / HintFadeDuration, 0.0f, 1.0f);
    }
}
