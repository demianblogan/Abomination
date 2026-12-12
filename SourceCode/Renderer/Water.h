#pragma once

#include "Renderer/Assets/MeshStore.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/Assets/TextureStore.h"
#include "Renderer/Camera/View.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/SceneFramebuffer.h"

#include "Renderer/OpenGL/GLTexture.h"

#include <entt/entt.hpp>
#include <glm/vec2.hpp>

#include <cstdint>

namespace Abomination::Renderer
{
    // The surface of water of a level (see World::BuildWaterSurface): a flat mesh in the world, the map of its ripples
    // and the color of its murk.
    struct WaterSurface
    {
        MeshHandle mesh;
        TextureHandle normals;
        TextureHandle color;

        // How far each point of the water is from the shores (see World::ShoreDistances): the texture, where its first
        // texel begins seen from above (east, north, meters) and how many meters it covers.
        GLTexture shoreDistances;
        glm::vec2 shoreCorner{0.0f};
        glm::vec2 shoreSize{1.0f};
    };

    // Draws the water over the finished world and sky (see Water.frag). Water shows what lies under it, so first the
    // colors and depths of the scene are copied: a shader may not read the picture it is drawing into. The copies are
    // made again when the size of the scene changes. A level without water (no WaterSurface entity) costs nothing.
    class WaterRenderer
    {
    public:
        WaterRenderer() = default;
        WaterRenderer(const WaterRenderer&) = delete;
        WaterRenderer& operator=(const WaterRenderer&) = delete;
        WaterRenderer(WaterRenderer&& other) noexcept;
        WaterRenderer& operator=(WaterRenderer&& other) noexcept;
        ~WaterRenderer();

        // Draws every WaterSurface of registry into scene, which is bound. time: seconds, the ripples run with it.
        RenderStatistics Draw(const entt::registry& registry, const View& view, const RenderAssets& assets,
                              const SystemShaders& systemShaders, const SceneLighting& lighting,
                              const SceneFramebuffer& scene, float time);

    private:
        void Release() noexcept;

        std::uint32_t m_colorCopyID = 0;
        std::uint32_t m_depthCopyID = 0;
        int m_width = 0;
        int m_height = 0;
    };
}
