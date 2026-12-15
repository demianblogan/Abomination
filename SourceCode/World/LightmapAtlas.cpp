#include "World/LightmapAtlas.h"

#include "Core/Threading/ParallelFor.h"
#include "World/MapCoordinates.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

namespace Abomination::World
{
    namespace
    {
        // How far a luxel is kept inside the outline of its face (map units, 3 cm): more than the offset rays start with
        // (see Baking::BakeDirectLight), so a ray from the edge of a floor does not start inside the wall beside it.
        constexpr double LuxelEdgeMargin = 1.0;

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
                LightmapFace face{.polygon = source.polygon,
                                  .normal = source.normal,
                                  .textureName = source.textureName,
                                  .luxelScale = source.luxelScale};
                const double faceLuxelSize = CalculateFaceLuxelSize(face, luxelSize);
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
                const auto luxelsAcross = [faceLuxelSize](double extent)
                {
                    return static_cast<int>(std::ceil(extent / faceLuxelSize)) + 1 + 2 * LightmapBorder;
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

    double CalculateFaceLuxelSize(const LightmapFace& face, double luxelSize)
    {
        return luxelSize * face.luxelScale;
    }

    glm::vec2 CalculateLightmapTexCoord(const LightmapFace& face, double atlasLuxelSize, const glm::dvec3& point)
    {
        const double luxelSize = CalculateFaceLuxelSize(face, atlasLuxelSize);

        // The point in luxels of the grid of the face; the luxel s is at texel position.x + border + s of the atlas, and
        // its center at half a texel more.
        const glm::dvec3 relative = point - face.origin;
        const double s = glm::dot(relative, face.uAxis) / luxelSize, t = glm::dot(relative, face.vAxis) / luxelSize;
        const glm::dvec2 texel(face.position.x + LightmapBorder + s + 0.5, face.position.y + LightmapBorder + t + 0.5);
        return glm::vec2(texel / static_cast<double>(LightmapAtlasSize));
    }

    glm::dvec3 CalculateLuxelPosition(const LightmapFace& face, double atlasLuxelSize, double s, double t)
    {
        const double luxelSize = CalculateFaceLuxelSize(face, atlasLuxelSize);

        // Everything in the coordinates of the plane: a point of the face is (dot with u, dot with v) from the origin.
        const auto toPlane = [&face](const glm::dvec3& point)
        {
            const glm::dvec3 relative = point - face.origin;
            return glm::dvec2(glm::dot(relative, face.uAxis), glm::dot(relative, face.vAxis));
        };
        glm::dvec2 point(s * luxelSize, t * luxelSize);

        // Inside a convex polygon whose corners go counter-clockwise seen from its front, a point is on the left of every
        // edge. The axes (u, v, normal) are right-handed, so counter-clockwise around the normal is counter-clockwise in
        // (u, v) too. The nearest point on the outline is looked for only if the point is outside.
        const std::size_t count = face.polygon.size();
        bool isInside = true;
        for (std::size_t i = 0; i < count && isInside; ++i)
        {
            const glm::dvec2 a = toPlane(face.polygon[i]), b = toPlane(face.polygon[(i + 1) % count]);
            const glm::dvec2 edge = b - a, toPoint = point - a;
            isInside = edge.x * toPoint.y - edge.y * toPoint.x >= -1e-9;
        }
        if (!isInside)
        {
            glm::dvec2 nearest = point;
            double nearestDistance = std::numeric_limits<double>::max();
            for (std::size_t i = 0; i < count; ++i)
            {
                const glm::dvec2 a = toPlane(face.polygon[i]), b = toPlane(face.polygon[(i + 1) % count]);
                const glm::dvec2 edge = b - a;
                const double along = std::clamp(glm::dot(point - a, edge) / std::max(glm::dot(edge, edge), 1e-12), 0.0, 1.0);
                const glm::dvec2 onEdge = a + edge * along;
                if (glm::distance(point, onEdge) < nearestDistance)
                {
                    nearestDistance = glm::distance(point, onEdge);
                    nearest = onEdge;
                }
            }
            point = nearest;
        }

        // A point on the outline lies on the corner of two faces (a floor and a wall): rays from there would start inside
        // the wall. Every point is kept LuxelEdgeMargin from every edge, pushed straight away from the edges it is closer
        // to (for a rectangle, a corner is pushed away from both of its edges).
        for (std::size_t i = 0; i < count; ++i)
        {
            const glm::dvec2 a = toPlane(face.polygon[i]), b = toPlane(face.polygon[(i + 1) % count]);
            const glm::dvec2 edge = b - a;
            const double edgeLength = glm::length(edge);
            if (edgeLength < 1e-9)
                continue;
            // The normal of the edge pointing inside (to the left of it), and how far inside the point is.
            const glm::dvec2 inward = glm::dvec2(-edge.y, edge.x) / edgeLength;
            const double inside = glm::dot(point - a, inward);
            if (inside < LuxelEdgeMargin)
                point += inward * (LuxelEdgeMargin - inside);
        }

        return face.origin + face.uAxis * point.x + face.vAxis * point.y;
    }
}

namespace Abomination::World
{
    void ChooseFaceFires(LightmapAtlas& atlas, std::span<const FireSource> fires)
    {
        // Every face on its own, writing only its own fires: the faces are shared among all cores (a hundred thousand
        // faces of the town, half a second on one core).
        const double luxelSize = atlas.luxelSize;
        const auto chooseFires = [fires, luxelSize](LightmapFace& face)
        {
            face.fires.fill(NoFire);

            // The box around the face. A luxel outside the face is moved onto it (see CalculateLuxelPosition), so every
            // luxel is inside the box of its corners too.
            glm::vec3 boxMinimum(std::numeric_limits<float>::max());
            glm::vec3 boxMaximum(std::numeric_limits<float>::lowest());
            for (const glm::dvec3& corner : face.polygon)
            {
                boxMinimum = glm::min(boxMinimum, ConvertMapPosition(corner));
                boxMaximum = glm::max(boxMaximum, ConvertMapPosition(corner));
            }

            // A fire whose range ends before the box lights none of its luxels (the falloff is 0 beyond the range). Most
            // fires of a large level are far from most faces, and most faces have no fire near at all: those are done
            // here, before a single luxel is found (finding them for every face took a second of the loading). The
            // nearest point of the box to the fire is the fire clamped into the box.
            std::vector<std::size_t> nearFires;
            for (std::size_t index = 0; index < fires.size(); ++index)
            {
                const FireSource& fire = fires[index];
                const glm::vec3 toBox = fire.position - glm::clamp(fire.position, boxMinimum, boxMaximum);
                if (glm::dot(toBox, toBox) < fire.light.range * fire.light.range)
                    nearFires.push_back(index);
            }
            if (nearFires.empty())
                return;

            // The middles of the luxels in game meters, found once for all the near fires.
            const glm::vec3 normal = glm::normalize(glm::vec3(ConvertMapDirection(face.normal)));
            const int width = face.size.x - 2 * LightmapBorder, height = face.size.y - 2 * LightmapBorder;
            std::vector<glm::vec3> luxels;
            luxels.reserve(static_cast<std::size_t>(std::max(0, width * height)));
            for (int t = 0; t < height; ++t)
                for (int s = 0; s < width; ++s)
                    luxels.push_back(ConvertMapPosition(CalculateLuxelPosition(face, luxelSize, s, t)));

            // (strength, index) of every fire that reaches the face: how strongly it would light the middle of its
            // brightest luxel if nothing stood in the way (its intensity, the brightness of its color for the eye, which
            // sees green brightest and blue darkest, the distance and the angle).
            std::vector<std::pair<float, int>> reached;
            for (const std::size_t index : nearFires)
            {
                const FireSource& fire = fires[index];
                const glm::vec3 color = fire.light.color;
                const float brightness = fire.light.intensity * (0.299f * color.r + 0.587f * color.g + 0.114f * color.b);

                float strongest = 0.0f;
                for (const glm::vec3& position : luxels)
                {
                    const glm::vec3 toFire = fire.position - position;
                    const float distanceSquared = glm::dot(toFire, toFire);
                    if (distanceSquared <= 0.0f)
                        continue;
                    const float facing = glm::dot(normal, toFire) / std::sqrt(distanceSquared);
                    if (facing > 0.0f)
                        strongest = std::max(strongest, brightness * facing *
                                                            Renderer::CalculateLightFalloff(fire.light.range,
                                                                                            distanceSquared));
                }
                if (strongest > 0.0f)
                    reached.emplace_back(strongest, static_cast<int>(index));
            }

            // The strongest first; at equal strength the fire found first, so every load chooses the same.
            std::ranges::sort(reached, [](const auto& a, const auto& b)
            {
                return a.first != b.first ? a.first > b.first : a.second < b.second;
            });
            for (std::size_t place = 0; place < face.fires.size() && place < reached.size(); ++place)
                face.fires[place] = reached[place].second;
        };

        Core::ParallelFor(atlas.faces.size(), 256, [&](std::size_t index) { chooseFires(atlas.faces[index]); });
    }
}
