#include "Gameplay/Player/Footsteps.h"

#include "Audio/AudioEngine.h"
#include "Core/Scene/Transform.h"
#include "Gameplay/GameplayState.h"
#include "Gameplay/Weapons/WeaponViewModel.h"
#include "Physics/CharacterBody.h"
#include "World/CollisionTrace.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <cmath>
#include <numbers>
#include <string>
#include <utility>

namespace Abomination::Gameplay
{
    namespace
    {
        constexpr float Pi = std::numbers::pi_v<float>;

        // Slower than this (meters per second) the player only shifts on the spot: no step.
        constexpr float SlowestStep = 1.0f;

        // How deep under the feet the ground is looked for (meters): a little more than a stair.
        constexpr double GroundReach = 0.5;

        // After a landing the next step waits this long (seconds), or the two would run together.
        constexpr float PauseAfterLanding = 0.15f;

        // Every step up to this much quieter than the last, at random: no two steps are alike.
        constexpr float QuietestStep = 0.8f;

        // The step of the surface under a landing, against a step of a run: lower (heavier) and louder.
        constexpr float LandingPitch = 0.85f;
        constexpr float LandingLoudness = 1.6f;
    }

    SurfaceSteps LoadSurfaceSteps(Audio::AudioEngine& audio, Audio::SoundGroup group, int maxVoices, float volume)
    {
        SurfaceSteps steps;
        const auto load = [&](World::Surface surface, const std::string& name, int variantCount)
        {
            const Audio::SoundEventHandle handle = LoadGameSound(audio, "Sounds/Player/Steps/" + name, variantCount,
                                                                 group, maxVoices);
            audio.GetSoundEvent(handle)->volume = volume;
            steps[static_cast<std::size_t>(surface)] = handle;
        };
        load(World::Surface::Stone, "Stone", 8);
        load(World::Surface::Metal, "Stone", 8);
        load(World::Surface::Wood, "Wood", 7);
        // Earth and dead grass; cloth and bodies are as soft.
        load(World::Surface::Earth, "Earth", 6);
        load(World::Surface::Cloth, "Earth", 6);
        load(World::Surface::Body, "Earth", 6);
        load(World::Surface::Water, "Water", 6);
        return steps;
    }

    Footsteps LoadFootsteps(Audio::AudioEngine& audio)
    {
        // Under everything else: the player hears them all the time.
        Footsteps footsteps;
        footsteps.steps = LoadSurfaceSteps(audio, Audio::SoundGroup::Effects, 3, 0.5f);
        return footsteps;
    }

    bool HasFootLanded(float previousPhase, float phase)
    {
        // Two dips in a whole swing: the same dip every half of it (pi). How far past the last dip the swing was, and how
        // far it has gone since; less than half a swing, or it did not go on but started again (another weapon).
        const float moved = std::fmod(phase - previousPhase + 2.0f * Pi, 2.0f * Pi);
        if (moved <= 0.0f || moved >= Pi)
            return false;
        const float sinceDip = std::fmod(previousPhase + 0.25f * Pi, Pi);
        return sinceDip + moved >= Pi;
    }

    std::optional<World::Surface> FindGroundSurface(const World::BrushSet& walls, const glm::vec3& feet)
    {
        // From a little above the feet: they stand right on the ground, or a hair in it.
        const glm::dvec3 start = glm::dvec3(feet) + glm::dvec3(0.0, 0.1, 0.0);
        const World::TraceResult down = World::TraceBox(World::CollisionWorld(walls), start,
                                                        start - glm::dvec3(0.0, 0.1 + GroundReach, 0.0), glm::dvec3(0.0));
        if (down.startsInSolid || down.fraction >= 1.0)
            return std::nullopt;
        return down.surface;
    }

    float CalculateStepVolume(float speed, float maxSpeed)
    {
        return speed < SlowestStep ? 0.0f : glm::mix(0.2f, 1.0f, glm::clamp(speed / maxSpeed, 0.0f, 1.0f));
    }

    void UpdateFootsteps(GameplayState& state, const entt::registry& registry, const World::BrushSet& walls,
                         Audio::AudioEngine& audio, std::optional<glm::vec3> position, float tickDuration)
    {
        Footsteps& footsteps = state.footsteps;
        footsteps.pause = glm::max(footsteps.pause - tickDuration, 0.0f);

        const Physics::CharacterBody& body = registry.get<Physics::CharacterBody>(state.player);
        if (body.isOnGround)
        {
            const glm::vec3 feet = registry.get<Core::Transform>(state.player).position -
                                   glm::vec3(0.0f, static_cast<float>(body.halfExtents.y), 0.0f);
            footsteps.surface = FindGroundSurface(walls, feet).value_or(footsteps.surface);
        }

        // The swing of the weapon follows the distance walked (see WeaponViewModelMotion): a step on every dip, so the ear
        // and the eyes agree at any speed.
        const WeaponViewModel* weapon = registry.try_get<WeaponViewModel>(state.player);
        if (weapon == nullptr)
            return;
        const float previousPhase = std::exchange(footsteps.previousPhase, weapon->motion.bobPhase);
        // Not in the tick of a landing either, which has a sound of its own.
        if (!body.isOnGround || !state.playerSounds.wasOnGround || footsteps.pause > 0.0f ||
            !HasFootLanded(previousPhase, footsteps.previousPhase))
            return;

        const float speed = glm::length(glm::vec2(body.velocity.x, body.velocity.z));
        const float volume = CalculateStepVolume(speed, state.movementSettings.maxSpeed);
        if (volume > 0.0f)
            audio.Play(footsteps.steps[static_cast<std::size_t>(footsteps.surface)], position, false,
                       volume * footsteps.random.GetFloat(QuietestStep, 1.0f));
    }

    void PlayLanding(GameplayState& state, Audio::AudioEngine& audio, std::optional<glm::vec3> position, float volume)
    {
        // The thud of the body, and under the feet the ground they came down on.
        Footsteps& footsteps = state.footsteps;
        audio.Play(state.playerSounds.land, position, false, volume);
        audio.Play(footsteps.steps[static_cast<std::size_t>(footsteps.surface)], position, false, volume * LandingLoudness,
                   LandingPitch);
        footsteps.pause = PauseAfterLanding;
    }
}
