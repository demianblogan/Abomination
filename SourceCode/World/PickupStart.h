#pragma once

#include <glm/vec3.hpp>

#include <string>

// Something to pick up as the map knows it: a point entity whose class name starts with "pickup_" ("pickup_health_large").
// Like the monsters (see MonsterStart), the World module only reads where it lies; the Gameplay module creates it (see
// Gameplay/Pickups/Pickups.h).
//
// The origin is on the floor: the thing itself hovers above it.
namespace Abomination::World
{
    struct PickupStart
    {
        // "pickup_health_large".
        std::string className;

        // The floor under it in game coordinates, and the way it faces before it starts to turn (yaw, radians).
        glm::vec3 origin{0.0f};
        float yaw = 0.0f;
    };
}
