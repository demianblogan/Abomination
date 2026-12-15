#include "Renderer/Camera/Frustum.h"

#include <glm/geometric.hpp>

namespace Abomination::Renderer
{
    Frustum CalculateFrustum(const glm::mat4& viewProjection)
    {
        // glm stores a matrix by columns: element [column][row]. The rows are gathered first.
        glm::vec4 rows[4];
        for (int row = 0; row < 4; ++row)
            rows[row] = glm::vec4(viewProjection[0][row], viewProjection[1][row], viewProjection[2][row],
                                  viewProjection[3][row]);

        Frustum frustum;
        frustum.planes = {rows[3] + rows[0], rows[3] - rows[0],  // left, right
                          rows[3] + rows[1], rows[3] - rows[1],  // bottom, top
                          rows[3] + rows[2], rows[3] - rows[2]}; // near, far

        // Normalized, so dot(normal, p) + distance is the distance of the point from the plane in meters, to compare with
        // the radius of a sphere.
        for (glm::vec4& plane : frustum.planes)
            plane /= glm::length(glm::vec3(plane));
        return frustum;
    }

    bool IsBoxInFrustum(const Frustum& frustum, const glm::vec3& minimum, const glm::vec3& maximum)
    {
        for (const glm::vec4& plane : frustum.planes)
        {
            const glm::vec3 furthest(plane.x >= 0.0f ? maximum.x : minimum.x, plane.y >= 0.0f ? maximum.y : minimum.y,
                                     plane.z >= 0.0f ? maximum.z : minimum.z);
            if (glm::dot(glm::vec3(plane), furthest) + plane.w < 0.0f)
                return false;
        }
        return true;
    }

    bool IsSphereInFrustum(const Frustum& frustum, const glm::vec3& center, float radius)
    {
        for (const glm::vec4& plane : frustum.planes)
            if (glm::dot(glm::vec3(plane), center) + plane.w < -radius)
                return false;
        return true;
    }
}
