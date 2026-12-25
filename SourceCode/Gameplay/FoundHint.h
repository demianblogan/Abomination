#pragma once

namespace Abomination::Gameplay
{
    // The hint of something found that has a button of its own (a letter, the flashlight): shown in the corner of the screen
    // for a few seconds, with that button (see UI::HUD).
    struct FoundHint
    {
        // Seconds since it was found (real time); large when there is no hint to show.
        float secondsSinceFound = 1000.0f;
    };

    // Something was found: its hint begins (again, if it was seen already).
    void BeginHint(FoundHint& hint) noexcept;

    // Once per frame while the game goes on, with the real time of the frame: the hint moves on.
    void UpdateHint(FoundHint& hint, float deltaTime) noexcept;

    // Takes the hint away at once (the level starts again).
    void HideHint(FoundHint& hint) noexcept;

    // How much of the hint is seen: 0 (none) .. 1. It fades in, stays three seconds and fades out.
    [[nodiscard]] float CalculateHintOpacity(const FoundHint& hint) noexcept;
}
