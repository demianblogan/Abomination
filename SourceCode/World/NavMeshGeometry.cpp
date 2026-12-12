#include "World/NavMeshGeometry.h"

#include "World/BrushGeometry.h"
#include "World/MapCoordinates.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace Abomination::World
{
    Navigation::NavMeshGeometry BuildNavMeshGeometry(const MapEntity& entity)
    {
        Navigation::NavMeshGeometry geometry;

        // The area, if the map limits it: its corners turned into game axes (map Y becomes game -Z, so the corners swap).
        if (const std::string* text = FindProperty(entity, "_navmesh_bounds"))
        {
            std::istringstream stream(*text);
            double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;
            if (stream >> x0 >> y0 >> x1 >> y1)
            {
                const glm::vec3 a = ConvertMapPosition({x0, y0, 0.0}), b = ConvertMapPosition({x1, y1, 0.0});
                geometry.area = Navigation::NavMeshGeometry::Area{.minimum = {std::min(a.x, b.x), std::min(a.z, b.z)},
                                                                  .maximum = {std::max(a.x, b.x), std::max(a.z, b.z)}};
            }
        }
        const auto isOutsideArea = [&geometry](const std::vector<glm::vec3>& corners)
        {
            if (!geometry.area.has_value())
                return false;
            return std::ranges::all_of(corners, [&](const glm::vec3& c) { return c.x < geometry.area->minimum.x; }) ||
                   std::ranges::all_of(corners, [&](const glm::vec3& c) { return c.x > geometry.area->maximum.x; }) ||
                   std::ranges::all_of(corners, [&](const glm::vec3& c) { return c.z < geometry.area->minimum.y; }) ||
                   std::ranges::all_of(corners, [&](const glm::vec3& c) { return c.z > geometry.area->maximum.y; });
        };

        for (const MapBrush& brush : entity.brushes)
        {
            // Sky brushes close the level from outside, where no dog ever goes; the lid of the sky over the whole level
            // would be the largest floor of all and take most of the time of the build.
            if (std::ranges::any_of(brush.faces, [](const MapFace& face) { return face.textureName == SkyTextureName; }))
                continue;

            for (const Core::ConvexPolygon& polygon : BuildBrushPolygons(brush))
            {
                if (polygon.size() < 3)
                    continue;

                // The polygon as a fan of triangles, counter-clockwise seen from outside the brush like the polygon (see
                // BuildLevelMesh): Recast takes a triangle whose normal points up enough as floor.
                std::vector<glm::vec3> corners;
                corners.reserve(polygon.size());
                for (const glm::dvec3& vertex : polygon)
                    corners.push_back(ConvertMapPosition(vertex));
                if (isOutsideArea(corners))
                    continue;

                const auto first = static_cast<int>(geometry.vertices.size());
                geometry.vertices.insert(geometry.vertices.end(), corners.begin(), corners.end());
                for (int corner = 1; corner + 1 < static_cast<int>(polygon.size()); ++corner)
                    geometry.indices.insert(geometry.indices.end(), {first, first + corner, first + corner + 1});
            }
        }
        return geometry;
    }
}
