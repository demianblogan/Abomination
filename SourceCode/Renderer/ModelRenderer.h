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

        // How far from the eyes the model is still drawn (meters, measured to its origin; 0: always): the trees and bushes
        // of the town, hundreds of them, each a model of its own, are left out beyond it, where the fog hides them anyway.
        // Its baked shadow stays.
        float drawDistance = 0.0f;

        // How far the wind sways the top of the model (meters, see MeshRenderer::windSway; 0: it stands still): the
        // bushes, their foot fixed in the ground.
        float windSway = 0.0f;
    };
}
