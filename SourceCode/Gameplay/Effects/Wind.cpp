#include "Gameplay/Effects/Wind.h"

#include "Renderer/Clouds.h"
#include "World/CollisionTrace.h"

#include <glm/geometric.hpp>

#include <cmath>

namespace Abomination::Gameplay
{
    namespace
    {
        // Higher than any level: a ray this long always leaves it.
        constexpr double SkyHeight = 500.0;
    }

    glm::vec3 GetWindDirection()
    {
        return glm::normalize(Renderer::Clouds::WindDirection);
    }

    float CalculateGust(const glm::vec3& position, float time)
    {
        // The numbers of Lit.vert (the gust of the grass).
        const float phase = position.x * 0.9f + position.z * 0.6f;
        return 0.75f + 0.25f * std::sin(time * 0.4f + phase * 0.15f);
    }

    bool IsUnderSky(const World::BrushSet& walls, const glm::vec3& point)
    {
        const glm::dvec3 start(point);
        const World::TraceResult up =
            World::TraceBox(World::CollisionWorld(walls), start, start + glm::dvec3(0.0, SkyHeight, 0.0), glm::dvec3(0.0));
        return !up.startsInSolid && (up.hasHitSky || up.fraction >= 1.0);
    }
}
