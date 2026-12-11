#pragma once

#include "Renderer/Debug/DebugLines.h"
#include "World/CollisionBrush.h"
#include "World/CollisionTrace.h"
#include "World/PlayerStart.h"

#include <glm/vec3.hpp>

#include <span>

namespace Abomination::World
{
    // What the collision tools of the debug overlay (the Physics tab of the World window) show. Changed from the overlay.
    struct CollisionDebugSettings
    {
        // The bounding box of every collider (collision brush).
        bool areColliderBoundsVisible = false;

        // The free-fly camera slides along walls instead of flying through them (see CameraHalfExtents).
        bool doesCameraCollide = false;
    };

    // The box of the free-fly camera when it collides: small, so it still fits through doors and between crates.
    inline constexpr glm::dvec3 CameraHalfExtents{0.25, 0.25, 0.25};

    // Adds the lines of the enabled collision tools: the bounds of the colliders (orange).
    void AddCollisionDebugLines(std::span<const CollisionBrush> brushes, const CollisionDebugSettings& settings,
                                Renderer::DebugLines& lines);
}
