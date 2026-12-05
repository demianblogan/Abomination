#include "World/LightmapAtlas.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace Abomination::World
{
    namespace
    {
        // Two directions at right angles in the plane of a face. Walls get a level u (along the floor) and v straight
        // down the wall; floors and ceilings get u along map X.
        void CalculatePlaneAxes(const glm::dvec3& normal, glm::dvec3& u, glm::dvec3& v)
        {
            const glm::dvec3 helper = std::abs(normal.z) < 0.9 ? glm::dvec3(0.0, 0.0, 1.0) : glm::dvec3(0.0, 1.0, 0.0);
            u = glm::normalize(glm::cross(helper, normal));
            v = glm::cross(normal, u);
        }

        // Lays the faces out in the atlas with this luxel size: every face gets its grid, then the grids go into rows,
        // the tallest first, each row as tall as its first grid (shelf packing: simple, and wasting little when the
        // grids are sorted). Returns false if they do not fit.
        bool Pack(std::span<const LightmapFaceSource> sources, double luxelSize, LightmapAtlas& atlas)
        {
            atlas.faces.clear();
            atlas.luxelSize = luxelSize;
            atlas.usedLuxelCount = 0;

            for (const LightmapFaceSource& source : sources)
            {
                LightmapFace face{.polygon = source.polygon, .normal = source.normal, .textureName = source.textureName};
                CalculatePlaneAxes(face.normal, face.uAxis, face.vAxis);

                // The extent of the face along both axes, from the corner reference point.
                double minimumS = std::numeric_limits<double>::max(), maximumS = std::numeric_limits<double>::lowest();
                double minimumT = minimumS, maximumT = maximumS;
                for (const glm::dvec3& corner : face.polygon)
                {
                    const double s = glm::dot(corner, face.uAxis), t = glm::dot(corner, face.vAxis);
                    minimumS = std::min(minimumS, s); maximumS = std::max(maximumS, s);
                    minimumT = std::min(minimumT, t); maximumT = std::max(maximumT, t);
                }

                // The origin is the point of the plane at the smallest s and t. A luxel sits on s = 0, 1, 2... luxels from
                // it, the last one at or past the far edge, so the face is covered from edge to edge.
                const glm::dvec3 onPlane = face.polygon.front() - face.uAxis * glm::dot(face.polygon.front(), face.uAxis) -
                                           face.vAxis * glm::dot(face.polygon.front(), face.vAxis);
                face.origin = onPlane + face.uAxis * minimumS + face.vAxis * minimumT;
                const auto luxelsAcross = [luxelSize](double extent)
                {
                    return static_cast<int>(std::ceil(extent / luxelSize)) + 1 + 2 * LightmapBorder;
                };
                face.size = glm::ivec2(luxelsAcross(maximumS - minimumS), luxelsAcross(maximumT - minimumT));
                if (face.size.x > LightmapAtlasSize || face.size.y > LightmapAtlasSize)
                    return false;
                atlas.faces.push_back(std::move(face));
            }

            // Tallest first; equal heights keep the order of the map, so the same map always gives the same atlas.
            std::vector<std::size_t> order(atlas.faces.size());
            std::iota(order.begin(), order.end(), std::size_t{0});
            std::ranges::stable_sort(order, [&](std::size_t a, std::size_t b)
                                     { return atlas.faces[a].size.y > atlas.faces[b].size.y; });

            glm::ivec2 cursor(0);
            int rowHeight = 0;
            for (const std::size_t index : order)
            {
                LightmapFace& face = atlas.faces[index];
                if (cursor.x + face.size.x > LightmapAtlasSize)
                {
                    cursor = glm::ivec2(0, cursor.y + rowHeight);
                    rowHeight = 0;
                }
                if (cursor.y + face.size.y > LightmapAtlasSize)
                    return false;

                face.position = cursor;
                cursor.x += face.size.x;
                rowHeight = std::max(rowHeight, face.size.y);
                atlas.usedLuxelCount += face.size.x * face.size.y;
            }
            return true;
        }
    }

    LightmapAtlas BuildLightmapAtlas(std::span<const LightmapFaceSource> faces)
    {
        LightmapAtlas atlas;
        double luxelSize = LightmapLuxelSize;
        while (!Pack(faces, luxelSize, atlas))
            luxelSize *= 2.0;
        return atlas;
    }

    glm::vec2 CalculateLightmapTexCoord(const LightmapFace& face, double luxelSize, const glm::dvec3& point)
    {
        // The point in luxels of the grid of the face; the luxel s is at texel position.x + border + s of the atlas, and
        // its center at half a texel more.
        const glm::dvec3 relative = point - face.origin;
        const double s = glm::dot(relative, face.uAxis) / luxelSize, t = glm::dot(relative, face.vAxis) / luxelSize;
        const glm::dvec2 texel(face.position.x + LightmapBorder + s + 0.5, face.position.y + LightmapBorder + t + 0.5);
        return glm::vec2(texel / static_cast<double>(LightmapAtlasSize));
    }
}
