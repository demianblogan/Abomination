#pragma once

#include "Renderer/Assets/MeshStore.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/Assets/TextureStore.h"
#include "Renderer/Camera/View.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/SceneFramebuffer.h"

#include "Renderer/LevelSunShadow.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/PlanarReflection.h"

#include <entt/entt.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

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

        // The height of the surface in the world (meters): the plane its reflection is mirrored in (see PlanarReflection).
        float height = 0.0f;

        // How far each point of the water is from the shores (see World::ShoreDistances): the texture, where its first
        // texel begins seen from above (east, north, meters) and how many meters it covers.
        GLTexture shoreDistances;
        glm::vec2 shoreCorner{0.0f};
        glm::vec2 shoreSize{1.0f};

        // How much each point of the water is covered from the sky by piers and bridges (see ShoreDistances::cover), on
        // the same grid as the distances.
        GLTexture cover;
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
        // reflection: the world mirrored in the water this frame (see PlanarReflection), or nullptr: then the water
        // reflects the reflection probes. levelSunShadow: the shadow of the sun of the level (see LevelSunShadow), so the
        // piers and bridges cast it on the water; nullptr: the water sees as much of the sun as the probes do.
        RenderStatistics Draw(const entt::registry& registry, const View& view, const RenderAssets& assets,
                              const SystemShaders& systemShaders, const SceneLighting& lighting,
                              const SceneFramebuffer& scene, float time, const PlanarReflection* reflection,
                              const LevelSunShadow* levelSunShadow);

        // Whether the reflection of the water is worth drawing this frame: the water is in view, and the last answer of the
        // GPU (an occlusion query: it counts the pixels of the water that pass the depth test) saw some of it. Inside the
        // chapel the lake is all around, in front of the eyes, but behind the walls: no reflection then. The answer comes
        // a few frames late, though: a "no" is believed only while the eyes are still where they were when it was asked
        // (turned by under 2 degrees, moved by under 10 cm). Turning quickly to the lake, the old "no" was believed for
        // those frames, and the reflection popped up in front of the eyes.
        [[nodiscard]] bool ShouldDrawReflection(const entt::registry& registry, const View& view) const;

    private:
        void Release() noexcept;

        std::uint32_t m_colorCopyID = 0;
        std::uint32_t m_seenQueryID = 0;
        bool m_isQueryPending = false;
        bool m_wasSeen = true;
        // Where the eyes were and which way they looked when the query of m_isQueryPending, and that of m_wasSeen, was
        // asked (world coordinates).
        glm::vec3 m_queryPosition{0.0f};
        glm::vec3 m_queryForward{0.0f};
        glm::vec3 m_answerPosition{0.0f};
        glm::vec3 m_answerForward{0.0f};
        std::uint32_t m_depthCopyID = 0;
        int m_width = 0;
        int m_height = 0;
    };
}
