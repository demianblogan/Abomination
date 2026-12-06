#pragma once

#include "Renderer/Assets/MeshStore.h"
#include "Renderer/Assets/ShaderStore.h"
#include "Renderer/Material.h"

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
    };
}
