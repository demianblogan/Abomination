#pragma once

#include "Renderer/Assets/MeshStore.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/Camera/View.h"
#include "Renderer/RenderSettings.h"
#include "Renderer/RenderSystem.h"

#include <entt/entt.hpp>

namespace Abomination::Renderer
{
    // Component: "the faces of this mesh are the sky". Together with Core::Transform they are drawn by DrawSky, not by
    // DrawMeshes: they have no material and no light, only the sky seen through them (see Sky.frag). The level makes
    // one such entity of all its sky brushes (see World::SkyTextureName).
    struct SkySurface
    {
        MeshHandle mesh;
    };

    // Draws every sky surface as seen through view, after the world: with the depth test, so the walls in front hide it,
    // and writing depth, so whatever is drawn later (sprites, the weapon) is hidden behind it as well. In wireframe mode
    // they are drawn with the wireframe shader like every mesh. Returns how much was drawn.
    RenderStatistics DrawSky(const entt::registry& registry, const View& view, const RenderAssets& assets,
                             const SystemShaders& systemShaders, const RenderSettings& settings);
}
