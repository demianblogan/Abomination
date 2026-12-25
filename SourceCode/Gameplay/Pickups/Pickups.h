#pragma once

#include "World/PickupStart.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace Abomination::Audio
{
    class AudioEngine;
}

namespace Abomination::Core
{
    struct Transform;
}

namespace Abomination::Renderer
{
    struct RenderAssets;
}

// The things lying in the level for the player to take (see PickupKinds.h): created from the pickup_* entities of the map
// (see World::PickupStart), they turn and bob above the floor and are taken by walking into them.
//
// They change while the level is played, so a restart destroys what is left of them and creates them all again (see
// Application::ResetLevel).
namespace Abomination::Gameplay
{
    struct GameplayState;

    // Component: a thing the player can take.
    struct Pickup
    {
        // Its kind (see GetPickupKinds).
        std::size_t kind = 0;

        // The floor under it, and how long it has been bobbing (seconds). It does not start at 0: things lying side by
        // side bob one after another, not all together like one board.
        glm::vec3 floor{0.0f};
        float bobTime = 0.0f;
    };

    // How high above the floor the middle of a thing is after bobbing for time seconds.
    [[nodiscard]] float CalculatePickupHeight(float time);

    // Whether the box of a character (its middle and half its size) touches the thing over this place of the floor. The
    // thing is taken from a box larger than it looks, a meter wide as in Quake: running past it is enough.
    [[nodiscard]] bool TouchesPickup(const glm::vec3& floor, const glm::vec3& characterCenter,
                                     const glm::vec3& characterHalfExtents);

    // Creates the pickups of the level. A class that is not known is skipped with a warning. isFlashlightFound: the
    // flashlight is left out, the player has it already (see Flashlight::isFound).
    [[nodiscard]] std::vector<entt::entity> SpawnPickups(entt::registry& registry, Renderer::RenderAssets& assets,
                                                         std::span<const World::PickupStart> starts,
                                                         bool isFlashlightFound = false);

    // One of every kind in a row on the floor in front of the player, to try them (see GameplayState::arePickupsDue).
    [[nodiscard]] std::vector<World::PickupStart> PlacePickupsInFront(const glm::vec3& playerFeet, float yaw);

    // The same for these classes: so many meters away, spacing meters from each other.
    [[nodiscard]] std::vector<World::PickupStart> PlacePickupsInFront(const glm::vec3& playerFeet, float yaw,
                                                                      std::span<const std::string_view> classNames,
                                                                      float distance, float spacing);

    // Destroys the pickups that are still there: before the level is replaced or put back to its start.
    void DestroyPickups(entt::registry& registry, std::span<const entt::entity> pickups);

    // The pickup system: moves them up and down and gives the player the ones they touch. Runs in FixedUpdate, after the
    // player has moved; their turning is done by UpdateSpinningEntities.
    void UpdatePickups(GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio, float tickDuration);
}
