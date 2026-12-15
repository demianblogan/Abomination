#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>

namespace Abomination::Renderer
{
    // What the camera sees: a pyramid with its top cut off (a frustum) between the near and the far plane, bounded by the
    // four sides of the screen. Something wholly outside it is not drawn at all (frustum culling): the video card would
    // only find out after transforming all its vertices that none of them lands on the screen.
    //
    // Six planes, their normals pointing inside, each stored as (normal, distance): a point p is inside a plane when
    // dot(normal, p) + distance >= 0, and inside the frustum when it is inside all six.
    struct Frustum
    {
        std::array<glm::vec4, 6> planes{};
    };

    // The frustum of a projection times a view matrix, in the coordinates of the world (Gribb and Hartmann): a point is on
    // the screen when its clip coordinates satisfy -w <= x <= w (and the same for y and z), and each of those six
    // inequalities, written with the rows of the matrix, is a plane: row 4 + row 1 >= 0 is the left side, row 4 - row 1
    // the right one, and so on.
    [[nodiscard]] Frustum CalculateFrustum(const glm::mat4& viewProjection);

    // Whether any part of the sphere may be inside the frustum: false only when it lies wholly behind one of the planes.
    // (A sphere near a corner outside two planes but behind neither is called visible: drawn for nothing, never wrongly
    // left out.)
    [[nodiscard]] bool IsSphereInFrustum(const Frustum& frustum, const glm::vec3& center, float radius);

    // Whether any part of the box (its lowest and highest corner) may be inside the frustum: false only when it lies
    // wholly behind one of the planes. Of the eight corners only the one furthest along the normal of a plane needs
    // checking against it: if even that one is behind, all are.
    [[nodiscard]] bool IsBoxInFrustum(const Frustum& frustum, const glm::vec3& minimum, const glm::vec3& maximum);
}
