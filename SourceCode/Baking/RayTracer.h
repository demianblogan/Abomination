#pragma once

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// Rays through the triangles of a level, for baking its light (see Documentation/ARCHITECTURE.md, section 6, lightmaps):
// "is the way from here to the lamp free?" for shadows, and "what does this ray hit first?" for the light reflected by the
// surfaces around. A bake asks hundreds of millions of times, so the triangles are sorted into a tree of boxes first.
namespace Abomination::Baking
{
    // A triangle of the level in meters, and a number the caller gives it to know later what was hit (which face, which
    // mesh).
    struct Triangle
    {
        glm::vec3 a{0.0f};
        glm::vec3 b{0.0f};
        glm::vec3 c{0.0f};
        std::uint32_t id = 0;
    };

    // Where a ray hit a triangle: how far along it (meters), which triangle (its index in GetTriangles of the tree, whose
    // order the tree sets; its id says what it is), and where in it, as the weights of b and c (the weight of a is
    // 1 - u - v): with them any value given at the corners (a texture coordinate, a lightmap coordinate) is found at the
    // point.
    struct RayHit
    {
        float distance = 0.0f;
        std::uint32_t triangle = 0;
        float u = 0.0f;
        float v = 0.0f;
    };

    // Möller-Trumbore: where the ray from origin along direction (any length; the distance is in its lengths) meets the
    // triangle, from both sides, or nothing. Exposed for the tests; the tree uses it for every triangle it tests.
    [[nodiscard]] std::optional<RayHit> IntersectTriangle(const Triangle& triangle, const glm::vec3& origin,
                                                          const glm::vec3& direction);

    // A bounding volume hierarchy (BVH): the triangles sorted into a tree of axis-aligned boxes, each box holding the boxes
    // or the few triangles inside it. A ray tests a box first and goes into it only if it passes through, so it tests a
    // few dozen triangles of a level instead of all of them. Built once; then read only, so many threads can trace through
    // it at once.
    class BoundingVolumeHierarchy
    {
    public:
        explicit BoundingVolumeHierarchy(std::vector<Triangle> triangles);

        // The nearest triangle the ray from origin along direction (length 1) hits closer than maxDistance, or nothing.
        [[nodiscard]] std::optional<RayHit> Intersect(const glm::vec3& origin, const glm::vec3& direction,
                                                      float maxDistance) const;

        // Whether any triangle lies on the ray closer than maxDistance: the question of a shadow. Faster than Intersect,
        // since the first triangle found is the answer.
        [[nodiscard]] bool IsOccluded(const glm::vec3& origin, const glm::vec3& direction, float maxDistance) const;

        [[nodiscard]] std::span<const Triangle> GetTriangles() const noexcept;
        [[nodiscard]] std::size_t GetNodeCount() const noexcept;

    private:
        // A box of the tree. A leaf (count above 0) holds triangles first .. first + count - 1 (of m_triangles, sorted so
        // that every leaf has its triangles side by side); an inner node (count 0) has its two children at first and
        // first + 1.
        struct Node
        {
            glm::vec3 minimum{0.0f};
            glm::vec3 maximum{0.0f};
            std::uint32_t first = 0;
            std::uint32_t count = 0;
        };

        void Split(std::uint32_t nodeIndex, std::vector<glm::vec3>& centers);

        template <bool StopAtFirst>
        std::optional<RayHit> Trace(const glm::vec3& origin, const glm::vec3& direction, float maxDistance) const;

        std::vector<Triangle> m_triangles;
        std::vector<Node> m_nodes;
    };
}
