#pragma once

#include "Audio/SoundGroup.h"
#include "Audio/SoundStore.h"
#include "Core/Assets/AssetHandle.h"

#include <cstddef>
#include <vector>

namespace Abomination::Audio
{
    // Something the game plays as a sound: "the player jumped", "a shotgun shot". It says which sound files may be played
    // and how, so every play sounds a little different.
    //
    // The problem it solves: the same file played ten times in a row sounds like a machine; the ear hears the repetition
    // at once. Real sounds never repeat exactly. So an event has a few variants (Jump1, Jump2, ...) and one of them is
    // chosen at random, and its pitch is changed a little at random.
    //
    // The events are kept by the AudioEngine, which hands out handles (SoundEventHandle): whoever plays a sound keeps only
    // the handle, so a volume tuned in the Audio window of the debug overlay changes the sound everywhere at once.
    struct SoundEvent
    {
        // The sounds to choose from, at random; at least one. The first one also identifies the event for the voice limit
        // (see ChooseVoice).
        std::vector<SoundHandle> variants;

        // The group whose volume it follows (see SoundGroup).
        SoundGroup group = SoundGroup::Effects;

        // 1 plays the sound as recorded, 0.5 at half the volume.
        float volume = 1.0f;

        // Times volume: the volume tuned by ear in the Audio window of the debug overlay and kept in its file (see
        // SoundTuning), set when the event is loaded. volume is what the code gives the sound; this corrects it.
        float tunedVolume = 1.0f;

        // The pitch changes at random by up to this part: 0.05 plays the sound between 5% lower and 5% higher (and
        // shorter or longer by as much, like a record played a bit faster or slower).
        float pitchVariation = 0.05f;

        // At most this many copies of the event play at once (see ChooseVoice).
        int maxVoices = 4;

        // In the world: up to this distance (meters) it plays at its full volume, at twice the distance at half of it, at
        // three times at a third. A large thing (a lake) is loud farther away than a small one.
        float fullVolumeDistance = 2.0f;

        // In the world: how much more the ear turned to it hears, 1 as from a point, 0 the same in both ears (a sound from
        // all around).
        float panning = 1.0f;

        // It comes from under the open sky: quieter and muffled while the player is in a building (see
        // AudioEngine::SetIndoors).
        bool isOutdoors = false;

        // Which of the variants played last (none yet: their number), so the same one never plays twice in a row.
        std::size_t lastVariant = static_cast<std::size_t>(-1);
    };

    // The variant to play next out of count (at least 2), any but the last one: draw is a random number below count - 1, and
    // the last one is skipped over, so every other one is as likely.
    [[nodiscard]] constexpr std::size_t SkipLastVariant(std::size_t draw, std::size_t last) noexcept
    {
        return draw >= last ? draw + 1 : draw;
    }

    using SoundEventHandle = Core::AssetHandle<SoundEvent>;
}
