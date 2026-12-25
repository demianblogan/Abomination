#pragma once

#include "Renderer/Assets/MeshData.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// Where a shot meets the body of a creature: its skin in the pose it is seen in now, not the box it collides with. The
// video card bends the skin only for the picture, so for a shot it is bent once more here, for the creature that was hit
// alone (some thousands of vertices: a small part of a millisecond).
namespace Abomination::Renderer
{
    // The skin of a model kept in ordinary memory: every vertex and the joints it follows (in the coordinates of the model
    // file, as in MeshData), and the triangles between them. Empty for a model without a skin.
    struct BodyMesh
    {
        std::vector<glm::vec3> positions;
        std::vector<VertexSkin> skin;
        std::vector<std::uint32_t> indices;
    };

    // Adds the skin of a part of a model to body. A part without a skin adds nothing.
    void AddToBodyMesh(BodyMesh& body, const MeshData& mesh);

    // Where every vertex of body is in the world: bent by skinningMatrices (see CalculateSkinningMatrices), then moved by
    // placement (from the model file to the world).
    [[nodiscard]] std::vector<glm::vec3> PoseBody(const BodyMesh& body, std::span<const glm::mat4> skinningMatrices,
                                                  const glm::mat4& placement);

    // Where a ray goes into a body and where it comes out on the other side.
    struct BodyHit
    {
        glm::vec3 entry{0.0f};

        // The direction the skin faces at entry (length 1), towards the start of the ray.
        glm::vec3 normal{0.0f, 1.0f, 0.0f};

        glm::vec3 exit{0.0f};
    };

    // The hit of a ray (direction of length 1) on the triangles between positions. A ray that passes the body by takes the
    // place of the skin nearest to it for both ends: the box of a dog is hit between its legs too, and the wound must not
    // hang in the air. Nothing only for a body without vertices.
    [[nodiscard]] std::optional<BodyHit> FindBodyHit(std::span<const glm::vec3> positions,
                                                     std::span<const std::uint32_t> indices, const glm::vec3& origin,
                                                     const glm::vec3& direction);
}
