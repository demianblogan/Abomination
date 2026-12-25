#include "Gameplay/Player/PlayerSystem.h"

#include "Audio/AudioEngine.h"
#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Core/Scene/TransformInterpolation.h"
#include "Gameplay/Camera/MouseLook.h"
#include "Gameplay/Characters/CharacterCollision.h"
#include "Gameplay/Player/Footsteps.h"
#include "Gameplay/Player/Player.h"
#include "Gameplay/Player/PlayerDeath.h"
#include "Physics/CharacterBody.h"
#include "Physics/CharacterMovement.h"
#include "Renderer/Debug/DebugLines.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

#include <cmath>
#include <optional>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        // The box of the player, drawn while the free-fly camera is used.
        constexpr glm::vec3 PlayerBoxColor{0.3f, 1.0f, 0.5f};

        // The boxes of the other characters: cyan, apart from the orange of the brushes.
        constexpr glm::vec3 CharacterBoxColor{0.2f, 0.85f, 1.0f};
    }

    void UpdatePlayerLook(GameplayState& state, entt::registry& registry, const Input::ActionStates& actions,
                          glm::vec2 mouseMovement, glm::vec2 stickTurn)
    {
        // The dead do not look around (see PlayerDeath).
        if (state.controlMode != ControlMode::Player || IsPlayerDead(state))
            return;

        state.playerController.CollectFrameInput(actions);
        LookAngles& look = registry.get<LookAngles>(state.player);
        state.playerController.UpdateRotation(look, mouseMovement);
        TurnByMouse(look, stickTurn, 1.0f);
    }

    void UpdatePlayer(GameplayState& state, entt::registry& registry, const Input::ActionStates& actions,
                      World::BrushSet brushes, float tickDuration)
    {
        PROFILE_ZONE();

        const Physics::MoveCommand command =
            state.controlMode == ControlMode::Player && !IsPlayerDead(state)
                ? state.playerController.CreateMoveCommand(registry.get<LookAngles>(state.player), actions)
                : Physics::MoveCommand{};

        // The player stops at the walls and at the other characters (the dogs).
        Physics::CharacterBody& body = registry.get<Physics::CharacterBody>(state.player);
        const std::span<const World::CollisionBrush> characters =
            GatherCharacterBoxes(registry, state.player, state.characterBoxMemory);
        Core::Transform& transform = registry.get<Core::Transform>(state.player);
        Physics::UpdateCharacter(body, transform, World::CollisionWorld(brushes, characters), state.physicsSettings,
                                 state.movementSettings, command, tickDuration);
        SlideOffCharacters(registry, state.player, brushes);
        UpdateStepSmoothing(registry.get<StepSmoothing>(state.player), body.steppedUpHeight, tickDuration);
    }

    float CalculateLandingVolume(float fallSpeed)
    {
        if (fallSpeed < MinimumLandingSoundSpeed)
            return 0.0f;

        // 0 at the quietest audible landing, 1 at FullLandingSoundSpeed and faster.
        const float loudness = glm::clamp((fallSpeed - MinimumLandingSoundSpeed) /
                                          (FullLandingSoundSpeed - MinimumLandingSoundSpeed), 0.0f, 1.0f);
        constexpr float QuietestVolume = 1.0f / 3.0f;

        return glm::mix(QuietestVolume, 1.0f, loudness);
    }

    void UpdatePlayerSounds(GameplayState& state, const entt::registry& registry, const World::BrushSet& walls,
                            Audio::AudioEngine& audio, float tickDuration)
    {
        PlayerSounds& sounds = state.playerSounds;
        const Physics::CharacterBody& body = registry.get<Physics::CharacterBody>(state.player);

        // "In the head" while the player is controlled, at the player otherwise.
        const std::optional<glm::vec3> position =
            state.controlMode == ControlMode::Player
                ? std::nullopt
                : std::optional<glm::vec3>(registry.get<Core::Transform>(state.player).position);

        // Only a real jump: running into a slope (the mound of a grave) also throws the player up off the ground.
        if (body.hasJumped)
            audio.Play(sounds.jump, position);

        // Before the landing, which sounds of the ground found here.
        UpdateFootsteps(state, registry, walls, audio, position, tickDuration);

        if (!sounds.wasOnGround && body.isOnGround)
        {
            const float volume = CalculateLandingVolume(-sounds.previousVerticalSpeed);
            if (volume > 0.0f)
            {
                PlayLanding(state, audio, position, volume);
                StartVibration(state.vibration, VibrationEvent::Landing, volume);
            }
        }

        sounds.wasOnGround = body.isOnGround;
        sounds.previousVerticalSpeed = body.velocity.y;
    }

    void AddPlayerDebugBox(const GameplayState& state, const entt::registry& registry, float interpolationFactor,
                           Renderer::DebugLines& debugLines)
    {
        if (state.controlMode != ControlMode::FreeFlyCamera)
            return;

        const glm::vec3 center = Core::CalculateDrawnTransform(registry, state.player, interpolationFactor).position;
        const glm::vec3 halfExtents(registry.get<Physics::CharacterBody>(state.player).halfExtents);
        debugLines.AddBox(center - halfExtents, center + halfExtents, PlayerBoxColor);
    }

    void AddCharacterDebugBoxes(const GameplayState& state, const entt::registry& registry, float interpolationFactor,
                                Renderer::DebugLines& debugLines)
    {
        for (const auto [entity, body, transform] : registry.view<const Physics::CharacterBody, const Core::Transform>().each())
        {
            if (entity == state.player)
                continue;

            // Drawn where the character is drawn: between its last two ticks.
            const glm::vec3 center = Core::CalculateDrawnTransform(registry, entity, interpolationFactor).position;
            const glm::vec3 halfExtents(body.halfExtents);
            debugLines.AddBox(center - halfExtents, center + halfExtents, CharacterBoxColor);
        }
    }
}
