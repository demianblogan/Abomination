#include "Baking/RayTracer.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace Abomination::Baking
{
    namespace
    {
        // A leaf holds at most this many triangles: fewer makes the tree deeper, more makes every leaf slower to test.
        constexpr std::uint32_t MaximumLeafSize = 4;

        // How many slices along an axis the split of a box tries (binned SAH: the centers of the triangles are sorted
        // into this many bins, and the split goes between two bins).
        constexpr int BinCount = 12;

        // The relative cost of testing a box against testing a triangle, in the surface area heuristic.
        constexpr float TraversalCost = 1.0f;

        float CalculateSurfaceArea(const glm::vec3& minimum, const glm::vec3& maximum)
        {
            const glm::vec3 size = glm::max(maximum - minimum, glm::vec3(0.0f));
            return 2.0f * (size.x * size.y + size.y * size.z + size.z * size.x);
        }

        // The slab test: the ray crosses each pair of parallel faces of the box (x, y, z) between two distances; it is
        // inside the box where all three ranges overlap. inverse is 1 / direction (precomputed: a division per ray, not
        // per box; a zero component gives infinity, which still works). Returns the distance where it enters the box, or
        // infinity if it misses it or enters it only beyond maxDistance.
        float IntersectBox(const glm::vec3& minimum, const glm::vec3& maximum, const glm::vec3& origin,
                           const glm::vec3& inverse, float maxDistance)
        {
            const glm::vec3 toMinimum = (minimum - origin) * inverse;
            const glm::vec3 toMaximum = (maximum - origin) * inverse;
            const glm::vec3 entering = glm::min(toMinimum, toMaximum), leaving = glm::max(toMinimum, toMaximum);
            const float enter = std::max(std::max(entering.x, entering.y), std::max(entering.z, 0.0f));
            const float leave = std::min(std::min(leaving.x, leaving.y), std::min(leaving.z, maxDistance));
            return enter <= leave ? enter : std::numeric_limits<float>::infinity();
        }
    }

    std::optional<RayHit> IntersectTriangle(const Triangle& triangle, const glm::vec3& origin, const glm::vec3& direction)
    {
        // The point of the triangle a + u (b - a) + v (c - a) equals the point of the ray origin + t direction. Solved by
        // Cramer's rule with the cross products below; u, v and u + v must lie within 0..1 for the point to be inside.
        const glm::vec3 edge1 = triangle.b - triangle.a, edge2 = triangle.c - triangle.a;
        const glm::vec3 p = glm::cross(direction, edge2);
        const float determinant = glm::dot(edge1, p);

        // Parallel to the plane of the triangle (or the triangle has no area): no single point.
        if (std::abs(determinant) < 1e-12f)
            return std::nullopt;

        const float inverse = 1.0f / determinant;
        const glm::vec3 fromA = origin - triangle.a;
        const float u = glm::dot(fromA, p) * inverse;
        if (u < 0.0f || u > 1.0f)
            return std::nullopt;

        const glm::vec3 q = glm::cross(fromA, edge1);
        const float v = glm::dot(direction, q) * inverse;
        if (v < 0.0f || u + v > 1.0f)
            return std::nullopt;

        const float t = glm::dot(edge2, q) * inverse;
        if (t <= 0.0f)
            return std::nullopt;

        return RayHit{.distance = t, .u = u, .v = v};
    }

    BoundingVolumeHierarchy::BoundingVolumeHierarchy(std::vector<Triangle> triangles)
        : m_triangles(std::move(triangles))
    {
        if (m_triangles.empty())
            return;

        std::vector<glm::vec3> centers;
        centers.reserve(m_triangles.size());
        for (const Triangle& triangle : m_triangles)
            centers.push_back((triangle.a + triangle.b + triangle.c) / 3.0f);

        // A tree of n leaves has 2n - 1 nodes; there are at most as many leaves as triangles.
        m_nodes.reserve(m_triangles.size() * 2);
        m_nodes.push_back(Node{.first = 0, .count = static_cast<std::uint32_t>(m_triangles.size())});
        Split(0, centers);
    }

    void BoundingVolumeHierarchy::Split(std::uint32_t nodeIndex, std::vector<glm::vec3>& centers)
    {
        // The box of the node: around all of its triangles.
        Node node = m_nodes[nodeIndex];
        node.minimum = glm::vec3(std::numeric_limits<float>::max());
        node.maximum = glm::vec3(std::numeric_limits<float>::lowest());
        glm::vec3 centerMinimum = node.minimum, centerMaximum = node.maximum;
        for (std::uint32_t i = node.first; i < node.first + node.count; ++i)
        {
            const Triangle& t = m_triangles[i];
            node.minimum = glm::min(node.minimum, glm::min(t.a, glm::min(t.b, t.c)));
            node.maximum = glm::max(node.maximum, glm::max(t.a, glm::max(t.b, t.c)));
            centerMinimum = glm::min(centerMinimum, centers[i]);
            centerMaximum = glm::max(centerMaximum, centers[i]);
        }
        m_nodes[nodeIndex] = node;
        if (node.count <= MaximumLeafSize)
            return;

        // The surface area heuristic: the chance that a ray passing through a box also passes through a box inside it is
        // about the ratio of their surface areas. So a split costs the area of each half times the number of its triangles;
        // the cheapest split along all three axes wins, unless leaving the node a leaf is cheaper.
        float bestCost = std::numeric_limits<float>::max();
        int bestAxis = -1, bestBin = 0;
        for (int axis = 0; axis < 3; ++axis)
        {
            const float extent = centerMaximum[axis] - centerMinimum[axis];
            if (extent <= 1e-6f)
                continue;

            struct Bin
            {
                glm::vec3 minimum{std::numeric_limits<float>::max()};
                glm::vec3 maximum{std::numeric_limits<float>::lowest()};
                std::uint32_t count = 0;
            };
            std::array<Bin, BinCount> bins{};
            const float scale = BinCount / extent;
            for (std::uint32_t i = node.first; i < node.first + node.count; ++i)
            {
                const int bin = std::min(BinCount - 1, static_cast<int>((centers[i][axis] - centerMinimum[axis]) * scale));
                const Triangle& t = m_triangles[i];
                bins[bin].minimum = glm::min(bins[bin].minimum, glm::min(t.a, glm::min(t.b, t.c)));
                bins[bin].maximum = glm::max(bins[bin].maximum, glm::max(t.a, glm::max(t.b, t.c)));
                ++bins[bin].count;
            }

            // The areas and counts left of every split, and right of it, gathered in one sweep each way.
            std::array<float, BinCount - 1> leftArea{}, rightArea{};
            std::array<std::uint32_t, BinCount - 1> leftCount{}, rightCount{};
            Bin left, right;
            for (int i = 0; i < BinCount - 1; ++i)
            {
                left.count += bins[i].count;
                left.minimum = glm::min(left.minimum, bins[i].minimum);
                left.maximum = glm::max(left.maximum, bins[i].maximum);
                leftCount[i] = left.count;
                leftArea[i] = left.count > 0 ? CalculateSurfaceArea(left.minimum, left.maximum) : 0.0f;

                const int j = BinCount - 1 - i;
                right.count += bins[j].count;
                right.minimum = glm::min(right.minimum, bins[j].minimum);
                right.maximum = glm::max(right.maximum, bins[j].maximum);
                rightCount[j - 1] = right.count;
                rightArea[j - 1] = right.count > 0 ? CalculateSurfaceArea(right.minimum, right.maximum) : 0.0f;
            }
            for (int i = 0; i < BinCount - 1; ++i)
            {
                const float cost = leftArea[i] * leftCount[i] + rightArea[i] * rightCount[i];
                if (leftCount[i] > 0 && rightCount[i] > 0 && cost < bestCost)
                {
                    bestCost = cost;
                    bestAxis = axis;
                    bestBin = i;
                }
            }
        }

        const float leafCost = CalculateSurfaceArea(node.minimum, node.maximum) * node.count;
        if (bestAxis < 0 || TraversalCost * CalculateSurfaceArea(node.minimum, node.maximum) + bestCost >= leafCost)
            return;

        // Sort the triangles of the node: those left of the split first (keeping their centers alongside).
        const float scale = BinCount / (centerMaximum[bestAxis] - centerMinimum[bestAxis]);
        std::uint32_t middle = node.first;
        for (std::uint32_t i = node.first; i < node.first + node.count; ++i)
        {
            const int bin = std::min(BinCount - 1, static_cast<int>((centers[i][bestAxis] - centerMinimum[bestAxis]) * scale));
            if (bin <= bestBin)
            {
                std::swap(m_triangles[i], m_triangles[middle]);
                std::swap(centers[i], centers[middle]);
                ++middle;
            }
        }

        // Two children side by side; the node becomes inner (count 0), pointing at the first of them.
        const auto leftIndex = static_cast<std::uint32_t>(m_nodes.size());
        m_nodes.push_back(Node{.first = node.first, .count = middle - node.first});
        m_nodes.push_back(Node{.first = middle, .count = node.first + node.count - middle});
        m_nodes[nodeIndex].first = leftIndex;
        m_nodes[nodeIndex].count = 0;
        Split(leftIndex, centers);
        Split(leftIndex + 1, centers);
    }

    template <bool StopAtFirst>
    std::optional<RayHit> BoundingVolumeHierarchy::Trace(const glm::vec3& origin, const glm::vec3& direction,
                                                         float maxDistance) const
    {
        if (m_nodes.empty())
            return std::nullopt;

        const glm::vec3 inverse = 1.0f / direction;
        std::optional<RayHit> nearest;
        float limit = maxDistance;

        // The nodes still to visit, each with the distance where the ray enters its box (tested once, when the node was
        // put here): a node is skipped if a hit found meanwhile is nearer than its box. The deeper a tree, the more it
        // needs; 64 is far more than any level needs.
        constexpr float Missed = std::numeric_limits<float>::infinity();
        struct Visit
        {
            std::uint32_t node;
            float enter;
        };
        std::array<Visit, 64> stack{};
        int depth = 0;
        const float toRoot = IntersectBox(m_nodes[0].minimum, m_nodes[0].maximum, origin, inverse, limit);
        if (toRoot != Missed)
            stack[depth++] = Visit{0, toRoot};
        while (depth > 0)
        {
            const Visit visit = stack[--depth];
            if (visit.enter > limit)
                continue;
            const Node& node = m_nodes[visit.node];

            if (node.count > 0)
            {
                for (std::uint32_t i = node.first; i < node.first + node.count; ++i)
                {
                    std::optional<RayHit> hit = IntersectTriangle(m_triangles[i], origin, direction);
                    if (hit.has_value() && hit->distance < limit)
                    {
                        hit->triangle = i;
                        if constexpr (StopAtFirst)
                        {
                            return hit;
                        }
                        else
                        {
                            nearest = hit;
                            limit = hit->distance;
                        }
                    }
                }
                continue;
            }

            // The children the ray passes through, the nearer one last, so it is visited first: a hit found in it shortens
            // the ray, and the farther child is then often skipped.
            const std::uint32_t left = node.first, right = node.first + 1;
            const float toLeft = IntersectBox(m_nodes[left].minimum, m_nodes[left].maximum, origin, inverse, limit);
            const float toRight = IntersectBox(m_nodes[right].minimum, m_nodes[right].maximum, origin, inverse, limit);
            const Visit nearer = toLeft < toRight ? Visit{left, toLeft} : Visit{right, toRight};
            const Visit farther = toLeft < toRight ? Visit{right, toRight} : Visit{left, toLeft};
            if (farther.enter != Missed)
                stack[depth++] = farther;
            if (nearer.enter != Missed)
                stack[depth++] = nearer;
        }
        return nearest;
    }

    std::optional<RayHit> BoundingVolumeHierarchy::Intersect(const glm::vec3& origin, const glm::vec3& direction,
                                                             float maxDistance) const
    {
        return Trace<false>(origin, direction, maxDistance);
    }

    bool BoundingVolumeHierarchy::IsOccluded(const glm::vec3& origin, const glm::vec3& direction, float maxDistance) const
    {
        return Trace<true>(origin, direction, maxDistance).has_value();
    }

    std::span<const Triangle> BoundingVolumeHierarchy::GetTriangles() const noexcept
    {
        return m_triangles;
    }

    std::size_t BoundingVolumeHierarchy::GetNodeCount() const noexcept
    {
        return m_nodes.size();
    }
}
