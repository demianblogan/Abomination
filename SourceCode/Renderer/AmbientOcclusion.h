#pragma once

#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/Camera/View.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/RenderSettings.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/SkinningBuffer.h"

#include <entt/entt.hpp>
#include <glm/mat4x4.hpp>

#include <cstdint>
#include <expected>
#include <functional>
#include <filesystem>
#include <string>

namespace Abomination::Renderer
{
    // How many pixels the ambient occlusion has along one side of a scene of sceneSize pixels: half of them, rounded up
    // (the last one covers the last pixel of the scene when it has an odd number).
    [[nodiscard]] int CalculateAmbientOcclusionSize(int sceneSize) noexcept;

    // Ambient occlusion: how much of the sky every pixel of the frame sees, the rest hidden by the surfaces close around
    // it (a corner, the foot of a wall, the gap under a crate, the ground under a dog). The light from everywhere (the
    // lightmap without its sun, the light probes) comes less into such places, and the baked light, measured a few
    // centimeters apart at best, misses the small ones; the moving models are not in it at all. Computed every frame
    // from the depth of what the camera sees (screen space), with GTAO (ground-truth ambient occlusion, Jimenez et al.
    // 2016): for every pixel a few directions across the screen, along each the highest surface on both sides (the
    // "horizon"), and the part of the sky between the two horizons the surface faces, as the exact formula for that
    // slice gives it. A frame:
    //   1. the depth of the scene from the camera into a texture of its own, half the size of the scene each way (see
    //      DrawSceneDepth): the scene itself is drawn later, and needs the occlusion already;
    //   2. AmbientOcclusion.comp: the occlusion of every pixel, each turned its own way from its 3 x 3 neighbours (a
    //      pattern of 4 x 4 pixels), so few directions together cover all of them, as noise;
    //   3. AmbientOcclusionBlur.comp: the average of 4 x 4 pixels of the same surface (by their depth), which takes the
    //      pattern away.
    // Lit.frag reads the result at its pixel (see the ambient occlusion of the light probes and the lightmap there).
    // Requires a current OpenGL context. Move-only.
    class SceneFramebuffer;

    class AmbientOcclusion
    {
    public:
        // Loads the two compute shaders from their files. On failure the compiler log.
        [[nodiscard]] static std::expected<AmbientOcclusion, std::string> Create(const std::filesystem::path& occlusionPath,
                                                                                const std::filesystem::path& blurPath);

        AmbientOcclusion(const AmbientOcclusion&) = delete;
        AmbientOcclusion& operator=(const AmbientOcclusion&) = delete;
        AmbientOcclusion(AmbientOcclusion&& other) noexcept;
        AmbientOcclusion& operator=(AmbientOcclusion&& other) noexcept;
        ~AmbientOcclusion();

        // Computes the occlusion of the frame seen through view, for a scene of sceneWidth x sceneHeight pixels, as
        // settings.ambientOcclusion asks (nothing when it is off: returns false). The meshes and models of registry are
        // drawn as DrawMeshes draws them (lighting for the wind of the grass), their numbers added to statistics. With
        // prepassScene (the scene after its depth prepass, see DrawDepthPrepass) its depth is shrunk to half and only what
        // the prepass leaves out (the leaves, the grass) is drawn over it: the scene is not drawn a second time. Leaves no
        // framebuffer bound for the scene.
        bool Update(const entt::registry& registry, const View& view, float interpolationFactor, const RenderAssets& assets,
                    const SystemShaders& systemShaders, const RenderSettings& settings, const SceneLighting& lighting,
                    SkinningBuffer& skinning, int sceneWidth, int sceneHeight, RenderStatistics& statistics,
                    const SceneFramebuffer* prepassScene = nullptr);

        // The same for whatever drawDepth draws into the framebuffer it is given (bound, cleared), seen through
        // projection from the eyes, with the surfaces that hide a point looked for within radius (meters): the weapon in
        // the hands and the hands, which the scene's depth does not hold (they are drawn over it with their own
        // projection). Computed as settings.ambientOcclusion asks, except its radius (false when it is off).
        bool Update(const std::function<void()>& drawDepth, const glm::mat4& projection, float radius,
                    const RenderSettings& settings, int sceneWidth, int sceneHeight);

        // Connects the result (see AmbientOcclusionTextureUnit) to a texture unit.
        void BindTexture(std::uint32_t unit) const;

        // Connects the depth it was computed from (half the size of the scene, the depth of the projection: 0..1) to a
        // texture unit: the screen-space reflections walk their rays over it (see ScreenReflections).
        void BindDepthTexture(std::uint32_t unit) const;

    private:
        AmbientOcclusion(GLShaderProgram occlusionProgram, GLShaderProgram blurProgram) noexcept;

        // Makes the textures for width x height pixels (again when the size changes).
        void CreateTextures(int width, int height);

        // Deletes the OpenGL objects (nothing for 0, a moved-from object).
        void Release() noexcept;

        GLShaderProgram m_occlusionProgram;
        GLShaderProgram m_blurProgram;
        std::uint32_t m_framebufferID = 0;
        std::uint32_t m_depthTextureID = 0;
        std::uint32_t m_noisyTextureID = 0;
        std::uint32_t m_resultTextureID = 0;
        int m_width = 0;
        int m_height = 0;
    };
}
