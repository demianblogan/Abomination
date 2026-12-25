#include "Renderer/Animation/PosedBody.h"

#include "Baking/RayTracer.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>

namespace Abomination::Renderer
{
    void AddToBodyMesh(BodyMesh& body, const MeshData& mesh)
    {
        if (mesh.skin.size() != mesh.vertices.size() || mesh.vertices.empty())
            return;

        const auto first = static_cast<std::uint32_t>(body.positions.size());
        for (const MeshVertex& vertex : mesh.vertices)
            body.positions.push_back(vertex.position);
        body.skin.insert(body.skin.end(), mesh.skin.begin(), mesh.skin.end());
        for (const std::uint32_t index : mesh.indices)
            body.indices.push_back(first + index);
    }

    std::vector<glm::vec3> PoseBody(const BodyMesh& body, std::span<const glm::mat4> skinningMatrices,
                                    const glm::mat4& placement)
    {
        // The same sum as in the vertex shader: every joint moves the vertex as much as its weight says.
        std::vector<glm::vec3> posed;
        posed.reserve(body.positions.size());
        for (std::size_t vertex = 0; vertex < body.positions.size(); ++vertex)
        {
            const glm::vec4 position(body.positions[vertex], 1.0f);
            const VertexSkin& skin = body.skin[vertex];
            glm::vec4 bent(0.0f);
            for (int slot = 0; slot < 4; ++slot)
                if (skin.weights[slot] > 0.0f && skin.joints[slot] < skinningMatrices.size())
                    bent += skinningMatrices[skin.joints[slot]] * position * skin.weights[slot];
            posed.push_back(glm::vec3(placement * bent));
        }
        return posed;
    }

    std::optional<BodyHit> FindBodyHit(std::span<const glm::vec3> positions, std::span<const std::uint32_t> indices,
                                       const glm::vec3& origin, const glm::vec3& direction)
    {
        // Every triangle on the way: the nearest is where the ray goes in, the farthest where it comes out.
        float nearest = std::numeric_limits<float>::max();
        float farthest = -1.0f;
        glm::vec3 normal(0.0f);
        for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3)
        {
            const Baking::Triangle triangle{.a = positions[indices[corner]],
                                            .b = positions[indices[corner + 1]],
                                            .c = positions[indices[corner + 2]]};
            const std::optional<Baking::RayHit> hit =
                Baking::IntersectTriangle(triangle, origin, direction);
            if (!hit.has_value())
                continue;
            farthest = std::max(farthest, hit->distance);
            if (hit->distance < nearest)
            {
                nearest = hit->distance;
                normal = glm::cross(triangle.b - triangle.a, triangle.c - triangle.a);
            }
        }
        if (farthest >= 0.0f && glm::dot(normal, normal) > 0.0f)
        {
            normal = glm::normalize(normal);
            if (glm::dot(normal, direction) > 0.0f)
                normal = -normal;
            return BodyHit{.entry = origin + direction * nearest, .normal = normal, .exit = origin + direction * farthest};
        }

        // Passed by: the vertex nearest to the ray. The skin there faces the ray more or less.
        std::optional<BodyHit> beside;
        float nearestSquared = std::numeric_limits<float>::max();
        for (const glm::vec3& position : positions)
        {
            const float along = std::max(glm::dot(position - origin, direction), 0.0f);
            const glm::vec3 toRay = origin + direction * along - position;
            const float squared = glm::dot(toRay, toRay);
            if (squared >= nearestSquared)
                continue;
            nearestSquared = squared;
            const glm::vec3 facing = toRay / std::max(glm::length(toRay), 1e-4f) - direction;
            const float length = glm::length(facing);
            beside = BodyHit{.entry = position, .normal = length > 1e-4f ? facing / length : -direction, .exit = position};
        }
        return beside;
    }
}
