#include "World/LevelWater.h"

#include "Core/Math/Plane.h"
#include "World/BrushGeometry.h"
#include "World/MapCoordinates.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace Abomination::World
{
    std::optional<WaterSurfaceData> BuildWaterSurface(const MapData& map)
    {
        WaterSurfaceData surface;
        for (const MapEntity& entity : map.entities)
        {
            const std::string* className = FindProperty(entity, "classname");
            if (className == nullptr || *className != WaterClassName)
                continue;

            for (const MapBrush& brush : entity.brushes)
            {
                const std::vector<Core::ConvexPolygon> polygons = BuildBrushPolygons(brush);
                for (std::size_t faceIndex = 0; faceIndex < polygons.size(); ++faceIndex)
                {
                    const Core::ConvexPolygon& polygon = polygons[faceIndex];
                    const MapFace& face = brush.faces[faceIndex];
                    if (polygon.size() < 3 || face.textureName == NoDrawTextureName)
                        continue;

                    // Only the faces whose outside looks up (the plane of a face tells its outside, see MapFace::points).
                    const std::optional<Core::Plane> plane =
                        Core::CreatePlaneFromPoints(face.points[0], face.points[1], face.points[2]);
                    if (!plane.has_value() || plane->normal.z < 0.7)
                        continue;

                    // Its corners in the game (y up), turned round if they go clockwise seen from above.
                    std::vector<glm::vec3> corners;
                    for (const glm::dvec3& point : polygon)
                        corners.push_back(ConvertMapPosition(point));
                    if (glm::cross(corners[1] - corners[0], corners[2] - corners[0]).y < 0.0f)
                        std::ranges::reverse(corners);

                    if (surface.textureName.empty())
                        surface.textureName = face.textureName;

                    // A fan from the first corner: counterclockwise seen from above, as OpenGL wants the front of a face.
                    const auto first = static_cast<std::uint32_t>(surface.mesh.vertices.size());
                    for (const glm::vec3& corner : corners)
                        surface.mesh.vertices.push_back(Renderer::MeshVertex{
                            .position = corner,
                            .texCoord = glm::vec2(corner.x, corner.z),
                            .normal = glm::vec3(0.0f, 1.0f, 0.0f),
                            .tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f),
                        });
                    for (std::uint32_t corner = 1; corner + 1 < corners.size(); ++corner)
                        surface.mesh.indices.insert(surface.mesh.indices.end(), {first, first + corner, first + corner + 1});
                }
            }
        }
        if (surface.mesh.indices.empty())
            return std::nullopt;
        return surface;
    }

    ShoreDistances BuildShoreDistances(const Renderer::MeshData& waterMesh, std::span<const CollisionBrush> brushes)
    {
        ShoreDistances result;
        if (waterMesh.vertices.empty())
            return result;

        // The water seen from above (east, north) and its height, and the grid over it with MaxShoreDistance to spare.
        glm::vec2 minimum(std::numeric_limits<float>::max());
        glm::vec2 maximum(std::numeric_limits<float>::lowest());
        float waterHeight = std::numeric_limits<float>::lowest();
        for (const Renderer::MeshVertex& vertex : waterMesh.vertices)
        {
            const glm::vec2 place(vertex.position.x, -vertex.position.z);
            minimum = glm::min(minimum, place);
            maximum = glm::max(maximum, place);
            waterHeight = std::max(waterHeight, vertex.position.y);
        }
        result.corner = minimum - MaxShoreDistance;
        const glm::vec2 size = maximum - minimum + 2.0f * MaxShoreDistance;
        result.width = static_cast<int>(std::ceil(size.x / ShoreTexelSize));
        result.height = static_cast<int>(std::ceil(size.y / ShoreTexelSize));

        // The solid texels: those whose middle, 5 cm over the water, is behind every plane of a brush (inside it). Only
        // brushes that reach that height are tried, and in each only the texels under its bounds.
        const double sectionHeight = waterHeight + 0.05;
        std::vector<bool> isSolid(static_cast<std::size_t>(result.width) * result.height, false);
        const auto toColumn = [&](double east)
        {
            return static_cast<int>(std::floor((east - result.corner.x) / ShoreTexelSize));
        };
        const auto toRow = [&](double north)
        {
            return static_cast<int>(std::floor((north - result.corner.y) / ShoreTexelSize));
        };
        for (const CollisionBrush& brush : brushes)
        {
            if (brush.bounds.minimum.y > sectionHeight || brush.bounds.maximum.y < sectionHeight)
                continue;

            // North is -z: the bounds of the brush along north are its z bounds turned round.
            const int firstColumn = std::max(toColumn(brush.bounds.minimum.x), 0);
            const int lastColumn = std::min(toColumn(brush.bounds.maximum.x), result.width - 1);
            const int firstRow = std::max(toRow(-brush.bounds.maximum.z), 0);
            const int lastRow = std::min(toRow(-brush.bounds.minimum.z), result.height - 1);
            for (int row = firstRow; row <= lastRow; ++row)
                for (int column = firstColumn; column <= lastColumn; ++column)
                {
                    const glm::dvec3 middle(result.corner.x + (column + 0.5) * ShoreTexelSize, sectionHeight,
                                            -(result.corner.y + (row + 0.5) * ShoreTexelSize));
                    const bool isInside = std::ranges::all_of(brush.planes, [&](const Core::Plane& plane)
                    {
                        return Core::CalculateSignedDistance(plane, middle) <= 1e-6;
                    });
                    if (isInside)
                        isSolid[static_cast<std::size_t>(row) * result.width + column] = true;
                }
        }

        // The distances: every solid texel at the edge of the solid (one of its 4 neighbours is water) stamps the distance
        // to itself on the texels around it, as far as MaxShoreDistance; each texel keeps the smallest. Only the edges
        // stamp: a texel inside the solid is never the nearest one to the water.
        const int reach = static_cast<int>(std::ceil(MaxShoreDistance / ShoreTexelSize));
        std::vector<float> distances(isSolid.size(), MaxShoreDistance);
        const auto solidAt = [&](int column, int row)
        {
            return column < 0 || row < 0 || column >= result.width || row >= result.height ||
                   isSolid[static_cast<std::size_t>(row) * result.width + column];
        };
        for (int row = 0; row < result.height; ++row)
            for (int column = 0; column < result.width; ++column)
            {
                if (!solidAt(column, row))
                    continue;
                distances[static_cast<std::size_t>(row) * result.width + column] = 0.0f;
                const bool isInner = solidAt(column - 1, row) && solidAt(column + 1, row) && solidAt(column, row - 1) &&
                                     solidAt(column, row + 1);
                if (isInner)
                    continue;
                for (int y = std::max(row - reach, 0); y <= std::min(row + reach, result.height - 1); ++y)
                    for (int x = std::max(column - reach, 0); x <= std::min(column + reach, result.width - 1); ++x)
                    {
                        float& distance = distances[static_cast<std::size_t>(y) * result.width + x];
                        distance = std::min(distance, std::hypot(float(x - column), float(y - row)) * ShoreTexelSize);
                    }
            }

        result.texels.resize(distances.size());
        for (std::size_t index = 0; index < distances.size(); ++index)
            result.texels[index] = static_cast<std::uint8_t>(std::lround(distances[index] / MaxShoreDistance * 255.0f));
        return result;
    }
}
