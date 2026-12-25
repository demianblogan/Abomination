#pragma once

#include <array>
#include <optional>

namespace Abomination::Gameplay
{
    // The story: four episodes of four levels, a letter in every level.
    inline constexpr int StoryEpisodeCount = 4;
    inline constexpr int LevelsPerEpisode = 4;

    // A level of the story: its episode and its number in it, both from 0.
    struct StoryLevel
    {
        int episode = 0;
        int level = 0;
    };

    // What the player knows of a level: whether they have got to it (its name is no secret any more), whether they have found
    // its letter.
    struct LetterRecord
    {
        bool isLevelReached = false;
        bool isFound = false;
    };

    // The letters of the story: one lies in every level (see PickupEffect::Letter). A letter found is told of by a hint in the
    // corner of the screen for a few seconds, and stays in the journal (see UI::LettersMenu) while the game runs, whatever
    // becomes of the level; a new game forgets them all.
    struct Letters
    {
        std::array<std::array<LetterRecord, LevelsPerEpisode>, StoryEpisodeCount> records{};

        // The level the player is in; empty in one that is not a part of the story (the test rooms).
        std::optional<StoryLevel> currentLevel;

        // Seconds since the last letter was found (real time); large when there is no hint to show.
        float secondsSinceFound = 1000.0f;
    };

    // The player has got to a level (empty: not a part of the story).
    void ReachStoryLevel(Letters& letters, std::optional<StoryLevel> level) noexcept;

    // A new game: no letter found, no level reached.
    void ForgetLetters(Letters& letters) noexcept;

    // The letter of the current level was picked up: it is in the journal from now on, and its hint begins.
    void FindLetter(Letters& letters) noexcept;

    // Once per frame while the game goes on, with the real time of the frame: the hint moves on.
    void UpdateLetterHint(Letters& letters, float deltaTime) noexcept;

    // Takes the hint away at once (the level starts again).
    void HideLetterHint(Letters& letters) noexcept;

    // How much of the hint is seen: 0 (none) .. 1. It fades in, stays three seconds and fades out.
    [[nodiscard]] float CalculateLetterHintOpacity(const Letters& letters) noexcept;
}
