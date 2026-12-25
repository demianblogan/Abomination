#pragma once

#include "Audio/AudioEngine.h"
#include "Audio/SoundEvent.h"
#include "Core/Math/Random.h"
#include "Core/Scene/Transform.h"
#include "Gameplay/Characters/Health.h"
#include "Gameplay/Effects/Tumbling.h"
#include "Renderer/Assets/ModelStore.h"
#include "Renderer/Assets/ShaderStore.h"
#include "World/BrushGrid.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Abomination::Renderer
{
    struct RenderAssets;
}

// The gibs: a body torn apart bursts into parts one can tell - its head, legs and hindquarters, its bare ribs, its guts -
// and scraps of meat. They fly out from where they were in the body, bleed on their way, stain what they hit, lie down on
// their flat side and sink into the floor when newer ones need the place. Only for the eyes and the ears: nothing in the
// game depends on them, so they move every frame, like the shells.
namespace Abomination::Gameplay
{
    struct GameplayState;

    // Values a designer tunes (in the Enemies window). Speeds in meters per second, times in seconds.
    struct GibSettings
    {
        // A shot from nearer than this (meters) that kills a monster, or hits its body, bursts it. From farther away and by
        // the axe a monster dies whole; its body bursts once the damage it took lying there reaches burstDamage (see
        // Health::overkill): three blows of the axe.
        float burstDistance = 3.0f;
        float burstDamage = 120.0f;

        // How fast the parts fly out (away from the middle of the body, more upwards, and along the shot that tore it),
        // and how fast they tumble. Heavy parts are slower (see DogParts in Gibs.cpp).
        float speed = 4.2f;
        float upSpeed = 3.0f;
        float shotSpeed = 2.0f;
        float spinSpeed = 12.0f;

        // A bounce: the part of the speed into the surface a chunk keeps (meat hardly bounces), and of the speed along
        // the surface (rubbing). Slower than restSpeed on a floor, it lies down.
        float bounce = 0.2f;
        float slide = 0.45f;
        float restSpeed = 0.6f;

        // How many bursts (groups of chunks) lie in the level at most: a new one beyond this makes the whole oldest group
        // sink into the floor, like the bodies (see Corpse). There is no time limit: the chunks lie until then.
        int maximumGroups = 6;
    };

    // Whether a dead body bursts: one alive a moment ago only by a shot from very near, one that lies there (isCorpse) by
    // enough damage too.
    [[nodiscard]] bool DoesBodyBurst(const Health& health, bool isCorpse, const GibSettings& settings);

    // A model of a part and the way it lies: on its flat side, the shortest side of its box pointing up.
    struct GibModel
    {
        Renderer::ModelHandle model;
        glm::vec3 thinAxis{0.0f, 1.0f, 0.0f};
        float halfThickness = 0.03f;
    };

    // The axis (x, y or z) along which a box of this size is the thinnest.
    [[nodiscard]] glm::vec3 FindThinAxis(const glm::vec3& size);

    // rotation turned by at most maximumAngle (radians) towards lying on a floor with this normal: thinAxis (of the model)
    // along the normal, up or down, whichever is nearer.
    [[nodiscard]] glm::quat TurnToLie(const glm::quat& rotation, const glm::vec3& thinAxis, const glm::vec3& normal,
                                      float maximumAngle);

    // One chunk: an entity drawn as one of the gib models, and how it moves.
    struct Gib
    {
        entt::entity entity = entt::null;

        // How it flies and spins (see Tumbling.h).
        Tumbler motion;
        glm::vec3 thinAxis{0.0f, 1.0f, 0.0f};
        float halfThickness = 0.03f;

        // The floor it fell on (nothing before): from then on it turns onto its flat side instead of tumbling.
        std::optional<glm::vec3> floorNormal;

        // How big the drops are that fall off it (0: none), and the seconds until the next.
        float dropSize = 0.0f;
        float secondsToDrop = 0.0f;

        // The burst it came from (the smaller, the older); it lies still; it sinks into the floor, and how deep it is.
        std::uint64_t group = 0;
        bool isResting = false;
        bool isSinking = false;
        float sunkDepth = 0.0f;
    };

    // Everything the gibs need between frames.
    struct Gibs
    {
        GibSettings settings;

        // The chunks in the level, and the number of the next burst.
        std::vector<Gib> gibs;
        std::uint64_t nextGroup = 0;

        // The parts of a dog, in the order of DogParts in Gibs.cpp.
        std::vector<GibModel> dogModels;
        Renderer::ShaderHandle shaderProgram;
        Audio::SoundEventHandle burstSound;
        Core::Random random;
    };

    // Loads the gib models and the sound of a burst, for the whole game.
    [[nodiscard]] Gibs LoadGibs(Renderer::RenderAssets& renderAssets, Audio::AudioEngine& audio);

    // The body of a dog (body: the middle of its box, and where it faces; isLying: a corpse) bursts: the sound, blood all
    // around, and the parts flying out from their places, pushed along shotDirection (the way the last shot went; zero for
    // none).
    void BurstIntoGibs(GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio, const Core::Transform& body,
                       bool isLying, const glm::vec3& shotDirection);

    // Once per frame (deltaTime, seconds): the chunks fall, tumble, bleed, bounce off the level and lie down; the chunks of
    // old groups sink into the floor and are gone.
    void UpdateGibs(GameplayState& state, entt::registry& registry, World::BrushSet brushes,
                    float deltaTime);

    // Removes every chunk (when the level is replaced).
    void ClearGibs(Gibs& gibs, entt::registry& registry);
}
