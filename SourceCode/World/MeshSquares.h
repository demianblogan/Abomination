#pragma once

#include "Renderer/Assets/MeshData.h"

#include <glm/vec3.hpp>

#include <vector>

namespace Abomination::World
{
    // A part of a mesh, and the sphere around it (game meters), so it is drawn only when the sphere is in view.
    struct MeshSquare
    {
        Renderer::MeshData mesh;
        glm::vec3 center{0.0f};
        float radius = 0.0f;
    };

    // Cuts a mesh of the level into squares of squareSize meters seen from above (x and z), each triangle into the square
    // of its middle, so a triangle is never cut and every square keeps only the vertices its triangles use. A mesh of one
    // texture of the level lies all over the town: whole, all of it was drawn in every pass (for the eyes, for the
    // ambient occlusion, for the reflection in the water), even behind the eyes. The squares come in no particular order;
    // none is empty. A mesh with a skin is not cut (nothing of the level has one).
    [[nodiscard]] std::vector<MeshSquare> SplitMeshIntoSquares(const Renderer::MeshData& mesh, float squareSize);
}
