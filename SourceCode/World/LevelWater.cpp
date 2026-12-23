#include "World/LevelWater.h"

#include "Core/Math/Plane.h"
#include "Core/Threading/ParallelFor.h"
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

    std::vector<glm::vec3> FindOpenWater(const Renderer::MeshData& waterMesh, const ShoreDistances& shore)
    {
        std::vector<glm::vec3> places;
        if (waterMesh.vertices.empty())
            return places;

        // The grid reaches MaxShoreDistance over the water on every side: there is no water there.
        const int margin = static_cast<int>(MaxShoreDistance / ShoreTexelSize);
        const int step = static_cast<int>(OpenWaterSpacing / ShoreTexelSize);
        const auto openTexel = static_cast<std::uint8_t>(OpenWaterShore / MaxShoreDistance * 255.0f);
        const float height = waterMesh.vertices.front().position.y;
        for (int row = margin; row < shore.height - margin; row += step)
            for (int column = margin; column < shore.width - margin; column += step)
            {
                // The texel of the square farthest from the shores, if it is far enough.
                std::uint8_t farthest = 0;
                glm::vec2 place(0.0f);
                for (int y = row; y < std::min(row + step, shore.height - margin); ++y)
                    for (int x = column; x < std::min(column + step, shore.width - margin); ++x)
                    {
                        const std::uint8_t distance = shore.texels[static_cast<std::size_t>(y) * shore.width + x];
                        if (distance > farthest)
                        {
                            farthest = distance;
                            place = shore.corner + (glm::vec2(x, y) + 0.5f) * ShoreTexelSize;
                        }
                    }
                // North is -z.
                if (farthest >= openTexel)
                    places.emplace_back(place.x, height, -place.y);
            }
        return places;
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

        // The solid texels: those whose middle, 5 cm over the water, is behind every plane of a brush (inside it). And the
        // covered ones: a line straight up from there, CoverHeight long, goes through a brush. Only brushes that reach
        // over the water and not higher than that are tried, and in each only the texels under its bounds.
        //
        // The rows are cut into bands of BandRows, shared among all cores: each band tries every brush but writes only its
        // own rows, so no two cores write one texel, and every texel ends the same whatever order the bands run in.
        const double sectionHeight = waterHeight + 0.05;
        std::vector<std::uint8_t> isSolid(static_cast<std::size_t>(result.width) * result.height, 0);
        std::vector<float> cover(isSolid.size(), 0.0f);
        const auto toColumn = [&](double east)
        {
            return static_cast<int>(std::floor((east - result.corner.x) / ShoreTexelSize));
        };
        const auto toRow = [&](double north)
        {
            return static_cast<int>(std::floor((north - result.corner.y) / ShoreTexelSize));
        };
        constexpr int BandRows = 32;
        const int bandCount = (result.height + BandRows - 1) / BandRows;
        const auto markBand = [&](std::size_t band)
        {
            const int bandFirstRow = static_cast<int>(band) * BandRows;
            const int bandLastRow = std::min(bandFirstRow + BandRows, result.height) - 1;
            for (const CollisionBrush& brush : brushes)
            {
                if (brush.bounds.minimum.y > sectionHeight + CoverHeight || brush.bounds.maximum.y < sectionHeight)
                    continue;

                // North is -z: the bounds of the brush along north are its z bounds turned round.
                const int firstColumn = std::max(toColumn(brush.bounds.minimum.x), 0);
                const int lastColumn = std::min(toColumn(brush.bounds.maximum.x), result.width - 1);
                const int firstRow = std::max(toRow(-brush.bounds.maximum.z), bandFirstRow);
                const int lastRow = std::min(toRow(-brush.bounds.minimum.z), bandLastRow);
                for (int row = firstRow; row <= lastRow; ++row)
                    for (int column = firstColumn; column <= lastColumn; ++column)
                    {
                        // The line up from the middle of the texel, bottom to top, as t = 0..1. Along it the distance to
                        // a plane changes evenly, from below to above: the part behind a plane (distance <= 0) is a piece
                        // of the line, from its start or up to its end; behind all the planes, the piece they share.
                        const glm::dvec3 bottom(result.corner.x + (column + 0.5) * ShoreTexelSize, sectionHeight,
                                                -(result.corner.y + (row + 0.5) * ShoreTexelSize));
                        const glm::dvec3 top = bottom + glm::dvec3(0.0, CoverHeight, 0.0);
                        double enter = 0.0;
                        double leave = 1.0;
                        for (const Core::Plane& plane : brush.planes)
                        {
                            const double below = Core::CalculateSignedDistance(plane, bottom);
                            const double above = Core::CalculateSignedDistance(plane, top);
                            if (below > 1e-6 && above > 1e-6)
                            {
                                leave = -1.0; // all of the line is in front of this plane: outside the brush
                                break;
                            }
                            // Where the distance crosses 0 (a plane that is level or slanted, not one along the line).
                            if (below > 1e-6)
                                enter = std::max(enter, below / (below - above));
                            else if (above > 1e-6)
                                leave = std::min(leave, below / (below - above));
                        }
                        if (enter > leave)
                            continue;

                        const std::size_t index = static_cast<std::size_t>(row) * result.width + column;
                        if (enter <= 0.0)
                            isSolid[index] = 1;
                        // Full cover up to a quarter of CoverHeight over the water, then less, to half at CoverHeight.
                        const float shade =
                            1.0f - 0.5f * static_cast<float>(std::clamp((enter - 0.25) / 0.75, 0.0, 1.0));
                        cover[index] = std::max(cover[index], shade);
                    }
            }
        };
        Core::ParallelFor(static_cast<std::size_t>(bandCount), 1, markBand);

        // The distances: every solid texel at the edge of the solid (one of its 4 neighbours is water) stamps the distance
        // to itself on the texels around it, as far as MaxShoreDistance; each texel keeps the smallest. Only the edges
        // stamp: a texel inside the solid is never the nearest one to the water.
        //
        // The distance of a texel to the one that stamps depends only on how far apart they are in columns and rows, so
        // all of them are calculated once, into stampDistances (the same numbers as before, without a square root for
        // every texel of every stamp). And the stamps are shared among the cores by bands of rows again: a band looks at
        // the edges within reach of its rows, and writes only its own rows.
        const int reach = static_cast<int>(std::ceil(MaxShoreDistance / ShoreTexelSize));
        const int stampSize = 2 * reach + 1;
        std::vector<float> stampDistances(static_cast<std::size_t>(stampSize) * stampSize);
        for (int y = -reach; y <= reach; ++y)
            for (int x = -reach; x <= reach; ++x)
                stampDistances[static_cast<std::size_t>(y + reach) * stampSize + (x + reach)] =
                    std::hypot(float(x), float(y)) * ShoreTexelSize;
        std::vector<float> distances(isSolid.size(), MaxShoreDistance);
        const auto solidAt = [&](int column, int row)
        {
            return column < 0 || row < 0 || column >= result.width || row >= result.height ||
                   isSolid[static_cast<std::size_t>(row) * result.width + column] != 0;
        };
        const auto stampBand = [&](std::size_t band)
        {
            const int bandFirstRow = static_cast<int>(band) * BandRows;
            const int bandLastRow = std::min(bandFirstRow + BandRows, result.height) - 1;
            for (int row = std::max(bandFirstRow - reach, 0); row <= std::min(bandLastRow + reach, result.height - 1); ++row)
                for (int column = 0; column < result.width; ++column)
                {
                    if (!solidAt(column, row))
                        continue;
                    if (row >= bandFirstRow && row <= bandLastRow)
                        distances[static_cast<std::size_t>(row) * result.width + column] = 0.0f;
                    const bool isInner = solidAt(column - 1, row) && solidAt(column + 1, row) &&
                                         solidAt(column, row - 1) && solidAt(column, row + 1);
                    if (isInner)
                        continue;
                    for (int y = std::max(row - reach, bandFirstRow); y <= std::min(row + reach, bandLastRow); ++y)
                    {
                        const float* stampRow = &stampDistances[static_cast<std::size_t>(y - row + reach) * stampSize];
                        for (int x = std::max(column - reach, 0); x <= std::min(column + reach, result.width - 1); ++x)
                        {
                            float& distance = distances[static_cast<std::size_t>(y) * result.width + x];
                            distance = std::min(distance, stampRow[x - column + reach]);
                        }
                    }
                }
        };
        Core::ParallelFor(static_cast<std::size_t>(bandCount), 1, stampBand);

        result.texels.resize(distances.size());
        for (std::size_t index = 0; index < distances.size(); ++index)
            result.texels[index] = static_cast<std::uint8_t>(std::lround(distances[index] / MaxShoreDistance * 255.0f));

        // The cover blurred: the average over a square CoverBlur wide around each texel, along the rows and then along
        // the columns (the same as over the whole square, at a fraction of the cost). A running sum: the texel that
        // enters the window is added, the one that leaves it taken away. Beyond the grid there is no cover.
        const int radius = static_cast<int>(std::lround(CoverBlur / ShoreTexelSize / 2.0f));
        const float windowSize = static_cast<float>(2 * radius + 1);
        const auto blur = [&](std::vector<float>& values, int count, int lineCount, std::size_t step, std::size_t lineStep)
        {
            std::vector<float> line(static_cast<std::size_t>(count));
            for (int lineIndex = 0; lineIndex < lineCount; ++lineIndex)
            {
                const std::size_t start = static_cast<std::size_t>(lineIndex) * lineStep;
                for (int index = 0; index < count; ++index)
                    line[index] = values[start + index * step];
                float sum = 0.0f;
                for (int index = 0; index < std::min(radius, count); ++index)
                    sum += line[index];
                for (int index = 0; index < count; ++index)
                {
                    if (index + radius < count)
                        sum += line[index + radius];
                    if (index - radius - 1 >= 0)
                        sum -= line[index - radius - 1];
                    values[start + index * step] = sum / windowSize;
                }
            }
        };
        blur(cover, result.width, result.height, 1, static_cast<std::size_t>(result.width));
        blur(cover, result.height, result.width, static_cast<std::size_t>(result.width), 1);
        result.cover.resize(cover.size());
        for (std::size_t index = 0; index < cover.size(); ++index)
            result.cover[index] = static_cast<std::uint8_t>(std::lround(std::clamp(cover[index], 0.0f, 1.0f) * 255.0f));
        return result;
    }
}
