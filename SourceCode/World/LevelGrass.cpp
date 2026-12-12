#include "World/LevelGrass.h"

#include "Core/Math/Units.h"
#include "World/MapCoordinates.h"

#include <glm/common.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <limits>
#include <map>
#include <utility>
#include <cmath>
#include <cstddef>
#include <random>
#include <vector>

namespace Abomination::World
{
    namespace
    {
        // The quads of a tuft, turned 60 degrees apart: seen from above, a star of six rays.
        constexpr int QuadsPerTuft = 3;

        // A face grows grass if its normal points at least this much up (the cosine of 45 degrees).
        constexpr double MinimumUpwardNormal = 0.7;

        // The roots go a little into the ground (map units, 1.5 cm), so no gap shows under a tuft on a face that is not
        // quite level.
        constexpr double RootDepth = 0.5;

        // How high above the ground a root is checked for brushes (map units, 6 cm): the ground face lies on the top
        // of its own brush, and a point exactly on it would count as inside.
        constexpr double SolidCheckHeight = 2.0;

        // Random numbers from a seed. std::mt19937 gives the same numbers on every compiler; the distributions of the
        // standard library do not, so fractions are made from its raw numbers here.
        class Random
        {
        public:
            explicit Random(std::uint32_t seed) : m_engine(seed) {}

            // A number from 0 up to (not including) 1.
            double Fraction() { return static_cast<double>(m_engine()) / 4294967296.0; }

            double Between(double minimum, double maximum) { return minimum + (maximum - minimum) * Fraction(); }

        private:
            std::mt19937 m_engine;
        };

        bool IsInsideBrush(const CollisionBrush& brush, const glm::dvec3& point)
        {
            const Core::BoundingBox& box = brush.bounds;
            if (point.x < box.minimum.x || point.y < box.minimum.y || point.z < box.minimum.z ||
                point.x > box.maximum.x || point.y > box.maximum.y || point.z > box.maximum.z)
                return false;
            // Inside a convex brush is behind every one of its planes.
            for (const Core::Plane& plane : brush.planes)
                if (Core::CalculateSignedDistance(plane, point) > 0.0)
                    return false;
            return true;
        }

        // The brushes whose boxes reach into the box of a face (game meters), with a margin: only these can cover a root on
        // it, so every root is checked against a few brushes, not all brushes of the level.
        std::vector<const CollisionBrush*> GatherBrushesNear(std::span<const CollisionBrush> brushes,
                                                             const Core::BoundingBox& area)
        {
            constexpr double Margin = 0.1;
            std::vector<const CollisionBrush*> result;
            for (const CollisionBrush& brush : brushes)
            {
                const Core::BoundingBox& box = brush.bounds;
                if (box.maximum.x < area.minimum.x - Margin || box.minimum.x > area.maximum.x + Margin ||
                    box.maximum.y < area.minimum.y - Margin || box.minimum.y > area.maximum.y + Margin ||
                    box.maximum.z < area.minimum.z - Margin || box.minimum.z > area.maximum.z + Margin)
                    continue;
                result.push_back(&brush);
            }
            return result;
        }

        // Adds one tuft standing at root (map units) on face.
        void AddTuft(Renderer::MeshData& mesh, const LightmapFace& face, double luxelSize, const glm::u8vec4& fires,
                     const glm::dvec3& root, double heightMeters, Random& random)
        {
            const double height = Core::MetersToMapUnits(heightMeters);
            const double halfWidth = height / 2.0;
            const glm::vec2 lightmapTexCoord = CalculateLightmapTexCoord(face, luxelSize, root);
            const glm::vec3 up = ConvertMapDirection({0.0, 0.0, 1.0});
            const glm::dvec3 bottom = root - glm::dvec3(0.0, 0.0, RootDepth);
            const glm::dvec3 top = root + glm::dvec3(0.0, 0.0, height);

            // The turn of the first quad around the root; the others follow it a third of a half turn apart.
            const double firstAngle = random.Between(0.0, glm::pi<double>());
            for (int quad = 0; quad < QuadsPerTuft; ++quad)
            {
                const double angle = firstAngle + glm::pi<double>() * quad / QuadsPerTuft;
                const glm::dvec3 side = glm::dvec3(std::cos(angle), std::sin(angle), 0.0) * halfWidth;
                const glm::vec3 tangent = ConvertMapDirection(glm::normalize(side));

                // Half of the quads show the picture mirrored, so the tufts do not all look alike. Images are loaded with
                // their bottom row first (Core::LoadImageFile): v = 0 at the roots, 1 at the tips.
                const bool isMirrored = random.Fraction() < 0.5;
                const float leftU = isMirrored ? 1.0f : 0.0f;
                const float rightU = 1.0f - leftU;

                const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
                const glm::dvec3 corners[] = {bottom - side, bottom + side, top + side, top - side};
                const glm::vec2 texCoords[] = {{leftU, 0.0f}, {rightU, 0.0f}, {rightU, 1.0f}, {leftU, 1.0f}};
                for (int corner = 0; corner < 4; ++corner)
                    mesh.vertices.push_back(Renderer::MeshVertex{
                        .position = ConvertMapPosition(corners[corner]),
                        .texCoord = texCoords[corner],
                        .normal = up,
                        .tangent = glm::vec4(tangent, 1.0f),
                        .lightmapTexCoord = lightmapTexCoord,
                        .fires = fires,
                    });

                // Two triangles facing one way and the same two facing the other way (the order of their corners
                // reversed): face culling throws away the pair that faces away from the camera, whichever side it looks
                // from.
                mesh.indices.insert(mesh.indices.end(), {first, first + 1, first + 2, first, first + 2, first + 3,
                                                         first, first + 2, first + 1, first, first + 3, first + 2});
            }
        }
    }

    Renderer::MeshData BuildGrassMesh(const LightmapAtlas& lightmap, std::span<const CollisionBrush> solidBrushes,
                                      const GrassSettings& settings)
    {
        Renderer::MeshData mesh;
        Random random(settings.seed);
        for (const LightmapFace& face : lightmap.faces)
        {
            if (face.normal.z < MinimumUpwardNormal || face.polygon.size() < 3)
                continue;

            const auto ground = std::ranges::find(settings.grounds, face.textureName, &GrassGround::textureName);
            if (ground == settings.grounds.end())
                continue;

            // The wide ground of the town (its luxels further apart, see LightmapFace::luxelScale): grass over all of it
            // was millions of tufts, 30 ms of the GPU a frame. It grows only inside the areas of the playable town, and
            // thinner; a face wholly outside them is skipped at once.
            const bool isWide = face.luxelScale > 1.0;
            const auto isInArea = [&settings](const glm::dvec3& point)
            {
                return std::ranges::any_of(settings.wideGroundAreas, [&point](const glm::dvec4& area)
                                           { return point.x >= area.x && point.y >= area.y && point.x <= area.z &&
                                                    point.y <= area.w; });
            };
            if (isWide)
            {
                glm::dvec2 low(face.polygon[0]), high(face.polygon[0]);
                for (const glm::dvec3& point : face.polygon)
                {
                    low = glm::min(low, glm::dvec2(point));
                    high = glm::max(high, glm::dvec2(point));
                }
                const bool touchesArea = std::ranges::any_of(settings.wideGroundAreas, [&](const glm::dvec4& area)
                                                             { return high.x >= area.x && high.y >= area.y &&
                                                                      low.x <= area.z && low.y <= area.w; });
                if (!touchesArea)
                    continue;
            }
            const double density = ground->tuftsPerSquareMeter * (isWide ? settings.wideGroundShare : 1.0);
            const double tuftsPerSquareUnit = density / (Core::UnitsPerMeter * Core::UnitsPerMeter);

            // The box of the face in game meters, for the brushes near it.
            std::vector<glm::dvec3> gamePoints;
            for (const glm::dvec3& point : face.polygon)
            {
                gamePoints.push_back(ConvertMapPositionPrecise(point));
                gamePoints.push_back(ConvertMapPositionPrecise(point + glm::dvec3(0.0, 0.0, SolidCheckHeight)));
            }
            const std::vector<const CollisionBrush*> nearBrushes =
                GatherBrushesNear(solidBrushes, Core::CalculateBoundingBox(gamePoints));

            glm::u8vec4 fires(Renderer::NoFireIndex);
            for (int place = 0; place < MaximumFiresPerFace; ++place)
                if (face.fires[place] != NoFire && face.fires[place] < Renderer::NoFireIndex)
                    fires[place] = static_cast<std::uint8_t>(face.fires[place]);

            // The face is cut into triangles like a fan (as LevelMesh does), and every triangle gets tufts by its area:
            // area * density of them, the fraction left over becoming one more tuft that often (a triangle that should
            // have 0.3 tufts gets one 3 times in 10).
            const glm::dvec3& corner = face.polygon[0];
            for (std::size_t vertex = 1; vertex + 1 < face.polygon.size(); ++vertex)
            {
                const glm::dvec3 edgeA = face.polygon[vertex] - corner;
                const glm::dvec3 edgeB = face.polygon[vertex + 1] - corner;
                const double area = glm::length(glm::cross(edgeA, edgeB)) / 2.0;
                const double expected = area * tuftsPerSquareUnit;
                const int count = static_cast<int>(expected) + (random.Fraction() < expected - std::floor(expected) ? 1 : 0);
                for (int tuft = 0; tuft < count; ++tuft)
                {
                    // A point spread evenly over the triangle: a and b are random in a square; the half of the square
                    // beyond the diagonal (a + b > 1) is folded back onto the other half, which is the triangle.
                    double a = random.Fraction();
                    double b = random.Fraction();
                    if (a + b > 1.0)
                    {
                        a = 1.0 - a;
                        b = 1.0 - b;
                    }
                    const glm::dvec3 root = corner + edgeA * a + edgeB * b;
                    const double height = random.Between(settings.minimumHeight, settings.maximumHeight);
                    if (isWide && !isInArea(root))
                        continue;

                    const glm::dvec3 checkPoint = ConvertMapPositionPrecise(root + glm::dvec3(0.0, 0.0, SolidCheckHeight));
                    bool isCovered = false;
                    for (const CollisionBrush* brush : nearBrushes)
                        if (IsInsideBrush(*brush, checkPoint))
                        {
                            isCovered = true;
                            break;
                        }
                    if (!isCovered)
                        AddTuft(mesh, face, lightmap.luxelSize, fires, root, height, random);
                }
            }
        }
        return mesh;
    }

    std::vector<GrassChunk> SplitGrassIntoChunks(const Renderer::MeshData& grass, float chunkSize)
    {
        // Every tuft is VerticesPerTuft vertices one after another and IndicesPerTuft indices of them (see AddTuft).
        constexpr std::size_t VerticesPerTuft = QuadsPerTuft * 4;
        constexpr std::size_t IndicesPerTuft = QuadsPerTuft * 12;

        // The square of every tuft by the root (the middle of the bottom edge of its first quad), its x and z (the
        // ground) divided by the size; std::map keeps the squares in one order, so the same grass gives the same chunks.
        std::map<std::pair<int, int>, GrassChunk> squares;
        for (std::size_t tuft = 0; (tuft + 1) * VerticesPerTuft <= grass.vertices.size(); ++tuft)
        {
            const std::size_t first = tuft * VerticesPerTuft;
            const glm::vec3 root = (grass.vertices[first].position + grass.vertices[first + 1].position) / 2.0f;
            const std::pair<int, int> square(static_cast<int>(std::floor(root.x / chunkSize)),
                                             static_cast<int>(std::floor(root.z / chunkSize)));
            Renderer::MeshData& mesh = squares[square].mesh;
            const auto offset = static_cast<std::uint32_t>(mesh.vertices.size());
            mesh.vertices.insert(mesh.vertices.end(), grass.vertices.begin() + static_cast<std::ptrdiff_t>(first),
                                 grass.vertices.begin() + static_cast<std::ptrdiff_t>(first + VerticesPerTuft));
            // The indices of the tuft counted from its first vertex, then from where it lies in the chunk.
            for (std::size_t index = tuft * IndicesPerTuft; index < (tuft + 1) * IndicesPerTuft; ++index)
                mesh.indices.push_back(grass.indices[index] - static_cast<std::uint32_t>(first) + offset);
        }

        std::vector<GrassChunk> chunks;
        for (auto& [square, chunk] : squares)
        {
            glm::vec3 minimum(std::numeric_limits<float>::max());
            glm::vec3 maximum(std::numeric_limits<float>::lowest());
            for (const Renderer::MeshVertex& vertex : chunk.mesh.vertices)
            {
                minimum = glm::min(minimum, vertex.position);
                maximum = glm::max(maximum, vertex.position);
            }
            chunk.center = (minimum + maximum) / 2.0f;
            // Half the diagonal of the box, and the most the wind moves a tip.
            chunk.radius = glm::length(maximum - minimum) / 2.0f + GrassWindSway;
            chunks.push_back(std::move(chunk));
        }
        return chunks;
    }

    std::vector<glm::vec3> BuildGrassShadowCasters(const Renderer::MeshData& grass)
    {
        std::vector<glm::vec3> triangles;
        triangles.reserve(grass.vertices.size() / 4 * 6);
        // The corners of every quad as AddTuft lays them: bottom left, bottom right, top right, top left.
        for (std::size_t first = 0; first + 3 < grass.vertices.size(); first += 4)
        {
            const glm::vec3& bottomLeft = grass.vertices[first].position;
            const glm::vec3& bottomRight = grass.vertices[first + 1].position;
            const glm::vec3& topLeft = grass.vertices[first + 3].position;
            const glm::vec3 middle = (bottomLeft + bottomRight) / 2.0f;
            const glm::vec3 halfWidth = (bottomRight - bottomLeft) / 2.0f * GrassShadowWidth;
            const glm::vec3 height = (topLeft - bottomLeft) * GrassShadowHeight;
            const glm::vec3 a = middle - halfWidth;
            const glm::vec3 b = middle + halfWidth;
            triangles.insert(triangles.end(), {a, b, b + height, a, b + height, a + height});
        }
        return triangles;
    }
}
