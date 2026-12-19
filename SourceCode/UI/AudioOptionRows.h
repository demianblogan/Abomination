#pragma once

#include "UI/DisplayOptionRows.h"
#include "UI/GameOptions.h"

namespace Abomination::Audio
{
    class AudioEngine;
}

namespace Abomination::UI
{
    // The rows of the Audio page, from the top: MASTER VOLUME, MUSIC, EFFECTS, MONSTERS, VOICE, AMBIENT and INTERFACE,
    // each a bar of diamonds. Like the rows of the Display page (see DisplayOptionRows): kept apart from RmlUi, so they can
    // be tested.
    inline constexpr int AudioRowCount = 7;

    [[nodiscard]] OptionRowView DescribeAudioRow(int row, const AudioOptions& options);

    // Moves the volume of a row a step (-1 quieter, 1 louder), stopping at the ends; or sets it to so many steps (a click
    // on a diamond). Return whether the options changed.
    bool ChangeAudioRow(int row, int step, AudioOptions& options);
    bool SetAudioRowSteps(int row, int steps, AudioOptions& options);

    [[nodiscard]] OptionHint GetAudioRowHint(int row);

    // Sets the volumes of the audio engine as the options say (see GetVolume).
    void ApplyAudioOptions(const AudioOptions& options, Audio::AudioEngine& audio);
}
