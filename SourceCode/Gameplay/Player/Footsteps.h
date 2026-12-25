#pragma once

#include "Audio/SoundEvent.h"
#include "Core/Math/Random.h"
#include "World/BrushGrid.h"
#include "World/Surface.h"

#include <glm/vec3.hpp>

#include <array>
#include <entt/entt.hpp>
#include <optional>

namespace Abomination::Audio
{
    class AudioEngine;
}

// The feet of the player: a step every time the weapon in the hands dips, by what is under them, and the landing.
namespace Abomination::Gameplay
{
    struct GameplayState;

    // The sounds of steps by surface; surfaces without their own share those of another.
    using SurfaceSteps = std::array<Audio::SoundEventHandle, World::SurfaceCount>;

    // The steps for feet of one kind: those of the player, the paws of the dogs. maxVoices of each sound at once.
    [[nodiscard]] SurfaceSteps LoadSurfaceSteps(Audio::AudioEngine& audio, Audio::SoundGroup group, int maxVoices,
                                                float volume);

    struct Footsteps
    {
        SurfaceSteps steps;

        // What the feet stood on last: kept in the air and over a gap too narrow to fall into.
        World::Surface surface = World::Surface::Stone;

        // Where the swing of the weapon was in the last tick (see WeaponViewModelMotion::bobPhase).
        float previousPhase = 0.0f;

        // Seconds until a step may sound again: right after a landing the feet are already on the ground.
        float pause = 0.0f;

        // How loud each step is.
        Core::Random random;
    };

    [[nodiscard]] Footsteps LoadFootsteps(Audio::AudioEngine& audio);

    // Whether a foot came down while the swing of the weapon went from previousPhase to phase (radians, 0..2 pi, always
    // forwards): the weapon dips twice in one whole swing, once for each foot, lowest at 3/4 pi and 7/4 pi.
    [[nodiscard]] bool HasFootLanded(float previousPhase, float phase);

    // What is under the feet (the middle of the bottom of the box, meters): the first brush up to half a meter below them;
    // nothing over a deeper gap. walls: the brushes of shots, the ones that are seen (see World::Level::GetShotBrushes).
    [[nodiscard]] std::optional<World::Surface> FindGroundSurface(const World::BrushSet& walls, const glm::vec3& feet);

    // How loud a step is at a speed (meters per second): silent when the player hardly moves, 0.4 at the slowest walk of the
    // stick (a quarter of maxSpeed), full at maxSpeed.
    [[nodiscard]] float CalculateStepVolume(float speed, float maxSpeed);

    // Once per tick, after the player has moved: the steps. position: nothing in the head of the player, or where they are
    // while the free-fly camera looks.
    void UpdateFootsteps(GameplayState& state, const entt::registry& registry, const World::BrushSet& walls,
                         Audio::AudioEngine& audio, std::optional<glm::vec3> position, float tickDuration);

    // The feet come down after a jump or a fall, volume 0..1 (see CalculateLandingVolume): both at once, so heavier and
    // lower than a step.
    void PlayLanding(GameplayState& state, Audio::AudioEngine& audio, std::optional<glm::vec3> position, float volume);
}
