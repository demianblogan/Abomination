#pragma once

#include "Renderer/SceneFramebuffer.h"

#include <cstdint>

namespace Abomination::Renderer
{
    // A copy of the depth of the scene at half its width and height, for see-through things that fade out softly where they
    // meet the world (the wisps of fog, see Sprite.frag): a shader may not read the depth it is tested against. Half the
    // size is enough for a soft edge, and copies a quarter of the texels. Requires a current OpenGL context. Move-only.
    class SceneDepthCopy
    {
    public:
        SceneDepthCopy() = default;
        SceneDepthCopy(const SceneDepthCopy&) = delete;
        SceneDepthCopy& operator=(const SceneDepthCopy&) = delete;
        SceneDepthCopy(SceneDepthCopy&& other) noexcept;
        SceneDepthCopy& operator=(SceneDepthCopy&& other) noexcept;
        ~SceneDepthCopy();

        // Copies the depth of scene (sceneWidth x sceneHeight pixels) as it is now. The texture is made again when the
        // size changes.
        void Capture(const SceneFramebuffer& scene, int sceneWidth, int sceneHeight);

        // Connects the copy to a texture unit. Only after Capture.
        void Bind(std::uint32_t unit) const;

    private:
        void Release() noexcept;

        std::uint32_t m_framebufferID = 0;
        std::uint32_t m_textureID = 0;
        int m_width = 0;
        int m_height = 0;
    };
}
