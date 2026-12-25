#pragma once

#include "Physics/Ragdoll.h"
#include "Renderer/Assets/ModelStore.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace Abomination::Audio
{
    class AudioEngine;
}

namespace Abomination::World
{
    struct BrushSet;
    struct CollisionBrush;
}

// The bodies of dead monsters, whatever kind they were: a body falls limp from the pose the monster died in (see
// LimpBody.h), thrown by the blow that killed it; characters walk through it, shots and the axe still hit it and push it;
// enough of them burst it into gibs; only the newest bodies are kept.
namespace Abomination::Gameplay
{
    struct GameplayState;
    struct LimpShape;

    // Values a designer tunes (in the Enemies window).
    struct CorpseSettings
    {
        Physics::RagdollSettings ragdoll;

        // How hard a pellet and the axe push the part of the body they hit (meters per second), how far around the hit it is
        // felt (meters), and how much of the push goes upwards besides: a body thrown along the floor only slides.
        float pelletPush = 2.2f;
        float axePush = 5.0f;
        float pushReach = 0.5f;
        float lift = 0.35f;
    };

    // Component of a dead monster: its body. Only the newest bodies are kept (GameplayState::maximumCorpses): an older one
    // sinks into the floor and is gone. Its transform and its box (Physics::CharacterBody) go around the body as it lies.
    struct Corpse
    {
        // The order of the deaths: the smallest number is the oldest body.
        std::uint64_t order = 0;

        // It sinks into the floor, and how far it has (meters).
        bool isSinking = false;
        float sunkDepth = 0.0f;
    };

    // Component of something hit in this tick: what pushes its body if it is dead, or dies of it. Gone after the tick.
    struct Blows
    {
        struct Blow
        {
            glm::vec3 place{0.0f};
            glm::vec3 direction{0.0f};
            glm::vec3 velocity{0.0f};
        };
        std::vector<Blow> blows;
    };

    // Notes that entity was hit at place and pushed along direction (length 1) by push (meters per second).
    void AddBlow(entt::registry& registry, entt::entity entity, const CorpseSettings& settings, const glm::vec3& place,
                 const glm::vec3& direction, float push);

    // How fast an old body sinks into the floor: through its whole height in about a second.
    inline constexpr float CorpseSinkSpeed = 0.5f;

    // The monster entity is dead and becomes a body: a Corpse, numbered after the bodies before it, falling limp as shape
    // describes, from the pose and with the velocity it had. Its animator is gone. Its own component (Dog, ...) is the
    // caller's to remove, with its death sound. brushes: what the body collides with.
    void LayDownCorpse(GameplayState& state, entt::registry& registry, entt::entity entity, const LimpShape& shape,
                       const Renderer::ModelStore& models, World::BrushSet brushes);

    // A body (alive a moment ago, or already lying) torn apart by its last shot, or by blows as it lay there (see
    // DoesBodyBurst), bursts into gibs, flying away from shotFrom (the eyes of the player, who shot it), and is gone. Tells
    // whether it burst.
    bool BurstIfTornApart(GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio, entt::entity entity,
                          const glm::vec3& shotFrom);

    // Once per tick: bodies shot to pieces burst; the bodies are pushed by the blows of this tick and fall through the level
    // (not against characters); when there are more than state.maximumCorpses, the oldest sink into the floor and are gone.
    void UpdateCorpses(GameplayState& state, entt::registry& registry, World::BrushSet brushes,
                       Audio::AudioEngine& audio, const glm::vec3& shotFrom, float tickDuration);
}
