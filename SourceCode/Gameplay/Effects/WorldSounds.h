#pragma once

#include "Audio/AudioEngine.h"
#include "Core/Math/Random.h"
#include "Gameplay/Effects/Crows.h"
#include "World/BrushGrid.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <entt/entt.hpp>
#include <optional>
#include <span>
#include <vector>

namespace Abomination::Renderer
{
    class ModelStore;
}

// The sounds of the level itself: the fires, the lake, the crows in the sky, the flies over the dead, and how much of
// the wind and of all that is outdoors comes in under a roof. Only for the ears, updated every frame.
//
// The wind itself is a stream of the application (Audio::Stream::Ambience), the same as behind the main menu.
namespace Abomination::Gameplay
{
    // A fire that burns loud enough to be heard now.
    struct FireSound
    {
        entt::entity flame = entt::null;
        Audio::VoiceId voice;

        // Its volume now and the one it goes to: a fire behind a wall is quieter, and it never jumps.
        float volume = 0.0f;
        float targetVolume = 0.0f;
    };

    // The flies over a body near the player.
    struct FlySound
    {
        glm::vec3 body{0.0f};
        Audio::VoiceId voice;

        // Where on its way round the body the buzzing is (radians); its volume as of a fire.
        float angle = 0.0f;
        float volume = 0.0f;
        float targetVolume = 0.0f;
    };

    struct WorldSounds
    {
        Audio::SoundEventHandle fire;
        Audio::SoundEventHandle lake;
        Audio::SoundEventHandle crow;
        Audio::SoundEventHandle fly;

        std::vector<FireSound> fires;
        std::vector<FlySound> flies;

        // The lake: its voice, where it is heard from (slides along the shore as the player walks) and how loud.
        Audio::VoiceId lakeVoice;
        glm::vec3 lakePlace{0.0f};
        glm::vec3 lakeTarget{0.0f};
        float lakeVolume = 0.0f;

        // How much the ears are under a roof: 0 outdoors, 1 in the middle of a building (goes there smoothly).
        float indoors = 0.0f;
        float targetIndoors = 0.0f;
        bool isFirstUpdate = true;

        // The dead in their sacks the flies circle over, found once for a level.
        std::optional<std::vector<glm::vec3>> bodies;

        // Seconds: until the places are looked at again, until the next crow.
        float secondsToLook = 0.0f;
        float secondsToCrow = 5.0f;

        Core::Random random;
    };

    [[nodiscard]] WorldSounds LoadWorldSounds(Audio::AudioEngine& audio);

    // How much of the space around a point is under the open sky, 0..1: of the point and the places around it that can be
    // reached from it in a straight line (not through a wall), the part that sees the sky. So a doorway is in between, and
    // outdoors close to a wall is still outdoors.
    [[nodiscard]] float CalculateOpenness(const World::BrushSet& walls, const glm::vec3& point);

    // A fire that may be heard: where it is and whether it sounds already.
    struct FirePlace
    {
        glm::vec3 position{0.0f};
        bool isSounding = false;
    };

    // Which fires are heard at ears: the nearest ones within reach, at most count, none closer than spacing to a nearer
    // one (the four flames of a bonfire are one fire). One that sounds already counts as a little nearer, so two at the same
    // distance do not take turns. Indices into fires, the nearest first.
    [[nodiscard]] std::vector<std::size_t> ChooseFires(std::span<const FirePlace> fires, const glm::vec3& ears, float reach,
                                                       float spacing, std::size_t count);

    // How loud something at distance is that must be silent at reach (on top of growing quieter with the distance, which the
    // sound engine does): 1 up to 6/10 of the reach, then down to 0.
    [[nodiscard]] float CalculateReachFade(float distance, float reach);

    // What the sounds of the level need to know of it.
    struct WorldSoundPlaces
    {
        World::BrushSet walls;
        // The open water (see World::FindOpenWater).
        std::span<const glm::vec3> water;
        const Crows& crows;
        const Renderer::ModelStore& models;
    };

    // Once per frame in the level, not while it is paused. ears: where the player hears from.
    void UpdateWorldSounds(WorldSounds& sounds, const entt::registry& registry, const WorldSoundPlaces& places,
                           const glm::vec3& ears, Audio::AudioEngine& audio, float deltaTime);

    // Stops them and forgets the level (when it is replaced or starts again); the next update starts anew.
    void ClearWorldSounds(WorldSounds& sounds, Audio::AudioEngine& audio);
}
