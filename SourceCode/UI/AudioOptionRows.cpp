#include "UI/AudioOptionRows.h"

#include "Audio/AudioEngine.h"
#include "Audio/SoundGroup.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // In the order of the rows.
        constexpr std::array<OptionHint, AudioRowCount> Hints = {{
            {"MASTER VOLUME", "How loud the whole game is. Every other volume is a part of this one."},
            {"MUSIC", "The music of the menus and of the levels."},
            {"EFFECTS", "The shots, the blows, the steps and everything the player does to the world."},
            {"MONSTERS", "The barks, the bites and the cries of the creatures of purgatory."},
            {"VOICE", "The breath, the groans and the cries of the player."},
            {"AMBIENT", "The sounds of the place itself: the wind, the rain, the fire of the torches."},
            {"INTERFACE", "The sounds of the menus and of the weapon wheel."},
        }};

        // The volume of a row (nullptr for a row there is not).
        int* FindVolume(int row, AudioOptions& options)
        {
            std::array<int*, AudioRowCount> volumes = {&options.master,   &options.music, &options.effects,
                                                       &options.monsters, &options.voice, &options.ambient,
                                                       &options.interfaceSounds};
            return row >= 0 && row < AudioRowCount ? volumes[static_cast<std::size_t>(row)] : nullptr;
        }
    }

    OptionRowView DescribeAudioRow(int row, const AudioOptions& options)
    {
        // FindVolume takes the options to change; describing only reads them.
        AudioOptions copy = options;
        const int* volume = FindVolume(row, copy);
        if (volume == nullptr)
            return {};
        const int steps = std::clamp(*volume, 0, OptionStepCount);
        // 0 to 10 steps shown as 0% to 100% of the loudness.
        return {.text = std::format("{}%", steps * 10), .isBar = true, .filledSteps = steps, .canDecrease = steps > 0,
                .canIncrease = steps < OptionStepCount};
    }

    bool ChangeAudioRow(int row, int step, AudioOptions& options)
    {
        int* volume = FindVolume(row, options);
        if (volume == nullptr)
            return false;
        return SetAudioRowSteps(row, *volume + step, options);
    }

    bool SetAudioRowSteps(int row, int steps, AudioOptions& options)
    {
        int* volume = FindVolume(row, options);
        if (volume == nullptr)
            return false;
        const int clamped = std::clamp(steps, 0, OptionStepCount);
        return std::exchange(*volume, clamped) != clamped;
    }

    OptionHint GetAudioRowHint(int row)
    {
        return row >= 0 && row < AudioRowCount ? Hints[static_cast<std::size_t>(row)] : OptionHint{};
    }

    void ApplyAudioOptions(const AudioOptions& options, Audio::AudioEngine& audio)
    {
        audio.SetMasterVolume(GetVolume(options.master));
        audio.SetGroupVolume(Audio::SoundGroup::Music, GetVolume(options.music));
        audio.SetGroupVolume(Audio::SoundGroup::Effects, GetVolume(options.effects));
        audio.SetGroupVolume(Audio::SoundGroup::Monsters, GetVolume(options.monsters));
        audio.SetGroupVolume(Audio::SoundGroup::Voice, GetVolume(options.voice));
        audio.SetGroupVolume(Audio::SoundGroup::Ambient, GetVolume(options.ambient));
        audio.SetGroupVolume(Audio::SoundGroup::Interface, GetVolume(options.interfaceSounds));
    }
}
