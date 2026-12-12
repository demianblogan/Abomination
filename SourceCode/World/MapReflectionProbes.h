#pragma once

#include "Renderer/ReflectionProbes.h"
#include "World/MapData.h"

#include <optional>

namespace Abomination::World
{
    // The class of a reflection probe in a map (see Renderer::ReflectionProbePlacement): a point entity at origin, with an
    // optional box "x0 y0 z0 x1 y1 z1" (map units, the corners of the room or street it serves, in any order).
    inline constexpr const char* ReflectionProbeClassName = "env_reflection";

    // The reflection probe an entity of the map is, in meters of the game; nothing for other entities or one without an
    // origin. A box that cannot be read (not six numbers) leaves the probe without a box.
    [[nodiscard]] std::optional<Renderer::ReflectionProbePlacement> ReadMapReflectionProbe(const MapEntity& entity);
}
