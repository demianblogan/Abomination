#pragma once

#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/RenderSettings.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/SkinningBuffer.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <entt/entt.hpp>

#include <cstdint>

namespace Abomination::Renderer
{
    // The shadow of the sun of the whole level, for the light shafts in the fog (see FogVolume): where a point of the air
    // sees the sun, and in what color. The lightmap holds the sun only on the faces; the fog between them needs to know it
    // for every point, sharply enough that the light through a window is a beam with edges. The level never moves, so it
    // is drawn once (again only when the level or its sun change), from the sun over the whole box of the level:
    //   - a depth map of everything that is not glass (see ShadowCasters::StaticLevel): a point behind it in the view
    //     of the sun is in shadow;
    //   - a depth map and a color map of the stained glass (see ShadowCasters::StainedGlass): a point behind the glass gets
    //     the sun in the color it lets through (the nearest pane to the sun; behind two panes, the color of the first).
    // 2048 x 2048 texels over the level and its surroundings (about 160 m): a texel of 8 cm, sharper than the cells of the
    // fog volume (12 pixels of the screen) anyway; 4096 cost the fog 3 times more, the reads spread over 4 times the memory
    // missing the cache of the GPU. Requires a current OpenGL
    // context. Move-only.
    class LevelSunShadow
    {
    public:
        static constexpr int Size = 2048;

        LevelSunShadow() = default;
        LevelSunShadow(const LevelSunShadow&) = delete;
        LevelSunShadow& operator=(const LevelSunShadow&) = delete;
        LevelSunShadow(LevelSunShadow&& other) noexcept;
        LevelSunShadow& operator=(LevelSunShadow&& other) noexcept;
        ~LevelSunShadow();

        // Draws the maps of the level in registry seen from the sun (towardsSun, length 1) over the box from boxMinimum to
        // boxMaximum (meters). Leaves no framebuffer bound for the scene: the caller binds its own afterwards.
        void Draw(const entt::registry& registry, const RenderAssets& assets, const SystemShaders& systemShaders,
                  const RenderSettings& settings, SkinningBuffer& skinning, const glm::vec3& towardsSun,
                  const glm::vec3& boxMinimum, const glm::vec3& boxMaximum);

        // Connects the depth map of the level (a sampler2DShadow), the color and the depth map of the glass (a sampler2D,
        // and a sampler2DShadow) to texture units.
        void Bind(std::uint32_t levelDepthUnit, std::uint32_t glassColorUnit, std::uint32_t glassDepthUnit) const;

        // Whether the maps have been drawn, where the sun was then, and the matrix that takes a point of the world into
        // their texture (x and y 0..1 across it, z the depth 0..1 from the sun).
        [[nodiscard]] bool IsDrawn() const noexcept;
        [[nodiscard]] const glm::vec3& GetTowardsSun() const noexcept;
        [[nodiscard]] const glm::mat4& GetWorldToTexture() const noexcept;

    private:
        // Deletes the OpenGL objects (nothing for 0, a moved-from object).
        void Release() noexcept;

        std::uint32_t m_levelFramebufferID = 0;
        std::uint32_t m_levelDepthID = 0;
        std::uint32_t m_glassFramebufferID = 0;
        std::uint32_t m_glassColorID = 0;
        std::uint32_t m_glassDepthID = 0;
        glm::vec3 m_towardsSun{0.0f};
        glm::mat4 m_worldToTexture{1.0f};
    };
}
