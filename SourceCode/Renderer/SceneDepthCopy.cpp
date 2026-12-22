#include "Renderer/SceneDepthCopy.h"

#include "Core/Logging/Log.h"
#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"

#include <glad/gl.h>

#include <algorithm>
#include <utility>

namespace Abomination::Renderer
{
    SceneDepthCopy::SceneDepthCopy(SceneDepthCopy&& other) noexcept
        : m_framebufferID(std::exchange(other.m_framebufferID, 0))
        , m_textureID(std::exchange(other.m_textureID, 0))
        , m_width(std::exchange(other.m_width, 0))
        , m_height(std::exchange(other.m_height, 0))
    {}

    SceneDepthCopy& SceneDepthCopy::operator=(SceneDepthCopy&& other) noexcept
    {
        if (this != &other)
        {
            Release();
            m_framebufferID = std::exchange(other.m_framebufferID, 0);
            m_textureID = std::exchange(other.m_textureID, 0);
            m_width = std::exchange(other.m_width, 0);
            m_height = std::exchange(other.m_height, 0);
        }
        return *this;
    }

    SceneDepthCopy::~SceneDepthCopy()
    {
        Release();
    }

    void SceneDepthCopy::Release() noexcept
    {
        // Nothing to delete for an object never used: it may be destroyed without an OpenGL context.
        if (m_framebufferID != 0)
            glDeleteFramebuffers(1, &m_framebufferID);
        if (m_textureID != 0)
            glDeleteTextures(1, &m_textureID);
        m_framebufferID = m_textureID = 0;
        m_width = m_height = 0;
    }

    void SceneDepthCopy::Capture(const SceneFramebuffer& scene, int sceneWidth, int sceneHeight)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Scene depth copy");

        const int width = std::max(sceneWidth / 2, 1);
        const int height = std::max(sceneHeight / 2, 1);
        if (width != m_width || height != m_height)
        {
            Release();

            // Depths are never blended: between a near and a far surface there is nothing.
            glCreateTextures(GL_TEXTURE_2D, 1, &m_textureID);
            glTextureStorage2D(m_textureID, 1, GL_DEPTH_COMPONENT32F, width, height);
            glTextureParameteri(m_textureID, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(m_textureID, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(m_textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(m_textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glObjectLabel(GL_TEXTURE, m_textureID, -1, "Scene depth copy");

            // Only a depth attachment: no color is drawn.
            glCreateFramebuffers(1, &m_framebufferID);
            glNamedFramebufferTexture(m_framebufferID, GL_DEPTH_ATTACHMENT, m_textureID, 0);
            glNamedFramebufferDrawBuffer(m_framebufferID, GL_NONE);
            glNamedFramebufferReadBuffer(m_framebufferID, GL_NONE);
            if (glCheckNamedFramebufferStatus(m_framebufferID, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                Core::Log::Write(Core::LogCategory::Renderer, Core::LogLevel::Error,
                                 "Framebuffer of the scene depth copy is incomplete");
            m_width = width;
            m_height = height;
        }
        scene.CopyDepthTo(m_framebufferID, m_width, m_height);
    }

    void SceneDepthCopy::Bind(std::uint32_t unit) const
    {
        glBindTextureUnit(unit, m_textureID);
    }
}
