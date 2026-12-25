#pragma once

#include <glm/vec3.hpp>

#include <functional>
#include <optional>
#include <span>

// How monsters that chase the player together keep out of each other's way: each looks a moment ahead and runs around the
// others instead of into them, so a pack spreads around the player by itself. Knows nothing of the registry or the level
// (see Monsters.cpp), so it can be tested on its own.
namespace Abomination::Gameplay
{
    // Another monster of the pack: the center of its box, and how it moves (m/s).
    struct PackMember
    {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
    };

    // Whether a box moved from position by way (meters, along the floor) touches none of the others. All boxes have the same
    // half size and do not turn. A box it already touches stops only a move further into it, not one along it or away.
    [[nodiscard]] bool IsWayClear(const glm::vec3& position, const glm::vec3& way, std::span<const PackMember> others,
                                  const glm::vec3& halfExtents);

    // Where to run instead of wanted (horizontal, length 1) at speed: the direction nearest to it in which it meets no other
    // within the next moment, turned up to two thirds of a half circle to either side. The others are taken to run on as
    // they do now, so one that runs ahead just as fast is not in the way. side is the side it goes around on: 0 before it
    // began to (the shorter way is taken), then 1 (left) or -1 (right). It keeps to that side while there is any way on it,
    // or it would run to and fro in front of a gap that opens and closes. isFree says whether the level lets it go that way
    // (walls, drops); asked only for the directions beside the wanted one. None: it has to wait.
    [[nodiscard]] std::optional<glm::vec3> SteerAroundPack(const glm::vec3& position, const glm::vec3& wanted, float speed,
                                                           std::span<const PackMember> others,
                                                           const glm::vec3& halfExtents, float& side,
                                                           const std::function<bool(const glm::vec3& way)>& isFree);
}
