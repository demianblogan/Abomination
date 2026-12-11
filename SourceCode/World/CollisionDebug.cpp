#include "World/CollisionDebug.h"

namespace Abomination::World
{
    namespace
    {
        constexpr glm::vec3 BoundsColor{1.0f, 0.55f, 0.1f};
    }

    void AddCollisionDebugLines(std::span<const CollisionBrush> brushes, const CollisionDebugSettings& settings,
                                Renderer::DebugLines& lines)
    {
        if (settings.areColliderBoundsVisible)
            for (const CollisionBrush& brush : brushes)
                lines.AddBox(glm::vec3(brush.bounds.minimum), glm::vec3(brush.bounds.maximum), BoundsColor);
    }
}
