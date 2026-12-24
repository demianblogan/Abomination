#pragma once

namespace Abomination::Gameplay
{
    // The letters of the story: one lies in every level (see PickupEffect::Letter). A letter found is told of by a hint in the
    // corner of the screen for a few seconds.
    struct Letters
    {
        // Seconds since the last letter was found (real time); large when there is no hint to show.
        float secondsSinceFound = 1000.0f;
    };

    // A letter was picked up: its hint begins.
    void FindLetter(Letters& letters) noexcept;

    // Once per frame while the game goes on, with the real time of the frame: the hint moves on.
    void UpdateLetterHint(Letters& letters, float deltaTime) noexcept;

    // Takes the hint away at once (the level starts again).
    void HideLetterHint(Letters& letters) noexcept;

    // How much of the hint is seen: 0 (none) .. 1. It fades in, stays three seconds and fades out.
    [[nodiscard]] float CalculateLetterHintOpacity(const Letters& letters) noexcept;
}
