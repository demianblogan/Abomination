#pragma once

#include "Renderer/Assets/MeshStore.h"
#include "Renderer/Assets/ShaderStore.h"
#include "Renderer/Material.h"

#include <glm/vec3.hpp>

namespace Abomination::Renderer
{
    // Component: "draw this entity as this mesh, of this material, with this shader program". Together with
    // Core::Transform (where) it makes an entity visible; the render system draws every entity that has both.
    // Only handles and numbers, no pointers: many entities share the same mesh and textures, and a component stays valid
    // when the stores move (like everything owned by Application) or when it is saved (0.8).
    struct MeshRenderer
    {
        MeshHandle mesh;
        Material material;
        ShaderHandle shaderProgram;

        // How far the wind sways the top of the mesh (meters, 0: not at all), for the grass. The vertex shader moves every
        // vertex sideways by this much times the square of its V texture coordinate (0 at the roots of the tufts, 1 at
        // their tips), so the roots stay in the ground and the tips swing most (see Lit.vert).
        float windSway = 0.0f;

        // A sphere around the mesh in the world (meters), for frustum culling: a mesh whose sphere is wholly outside the
        // view is not drawn (see Renderer::IsSphereInFrustum). A radius of 0: no sphere, always drawn (the level, whose
        // meshes, one per texture, reach all over it).
        glm::vec3 boundsCenter{0.0f};
        float boundsRadius = 0.0f;

        // Not drawn when the nearest point of its sphere is farther from the camera than this (meters), 0: at any
        // distance. The grass: a tuft far away covers a few pixels, and the fog hides it anyway.
        float drawDistance = 0.0f;
    };
}
