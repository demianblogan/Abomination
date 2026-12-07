#pragma once

#include "Renderer/Assets/ModelStore.h"
#include "Renderer/Assets/ShaderStore.h"

namespace Abomination::Renderer
{
    // Component: "draw this entity as this model, with this shader program". Like MeshRenderer, but for a model loaded
    // from a file, whose parts each have their own mesh, texture and place in the model. The render system draws every
    // part at the entity's Core::Transform combined with the part's transform.
    struct ModelRenderer
    {
        ModelHandle model;
        ShaderHandle shaderProgram;

        // A model standing in the level for good (a dead tree, a bush): its shadow of the sun is baked into the lightmap
        // (see Baking::BakeScene::shadowCasters), so it is left out of the shadow map of the sun, which holds only what
        // moves (the dogs, the bodies; see ShadowCasters::MovingModels). A second shadow would darken the baked one.
        bool hasBakedShadow = false;
    };
}
