#include "Renderer/OpenGL/GLFramebuffer.h"

#include "Core/Logging/Log.h"

#include <glad/gl.h>

#include <array>
#include <cassert>
#include <string>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // A texture of one level (no mipmaps: it is drawn into at its own size), read with the given filter.
        GLuint CreateAttachmentTexture(GLenum format, int width, int height, GLint filter)
        {
            GLuint textureID = 0;
            glCreateTextures(GL_TEXTURE_2D, 1, &textureID);
            glTextureStorage2D(textureID, 1, format, width, height);

            glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, filter);
            glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, filter);
            glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

            return textureID;
        }
    }

    GLFramebuffer GLFramebuffer::Create(int width, int height, std::string_view debugName)
    {
        // A texture of 0 pixels is an OpenGL error (a minimized window has a height of 0: nothing is drawn then).
        assert(width > 0 && height > 0);

        // The color is blended between texels when it is read: a scene drawn smaller than the screen (see
        // RenderSettings::renderScale) is stretched over it smoothly; at the size of the screen every pixel reads the middle
        // of its own texel, exactly. The depth is never stretched.
        const GLuint colorTextureID = CreateAttachmentTexture(GL_RGBA16F, width, height, GL_LINEAR);
        const GLuint depthTextureID = CreateAttachmentTexture(GL_DEPTH_COMPONENT32F, width, height, GL_NEAREST);

        // The framebuffer itself holds no pixels: it only says which textures the fragment shader output 0 and the depth
        // test write into.
        GLuint framebufferID = 0;
        glCreateFramebuffers(1, &framebufferID);
        glNamedFramebufferTexture(framebufferID, GL_COLOR_ATTACHMENT0, colorTextureID, 0);
        glNamedFramebufferTexture(framebufferID, GL_DEPTH_ATTACHMENT, depthTextureID, 0);

        // Names for RenderDoc: "Scene", "Scene color", "Scene depth".
        const std::string colorName = std::string(debugName) + " color";
        const std::string depthName = std::string(debugName) + " depth";
        glObjectLabel(GL_FRAMEBUFFER, framebufferID, static_cast<GLsizei>(debugName.size()), debugName.data());
        glObjectLabel(GL_TEXTURE, colorTextureID, static_cast<GLsizei>(colorName.size()), colorName.data());
        glObjectLabel(GL_TEXTURE, depthTextureID, static_cast<GLsizei>(depthName.size()), depthName.data());

        // Both formats must be supported by every OpenGL 4.6 driver, so an incomplete framebuffer means a bug here.
        const GLenum status = glCheckNamedFramebufferStatus(framebufferID, GL_FRAMEBUFFER);
        if (status != GL_FRAMEBUFFER_COMPLETE)
        {
            Core::Log::Write(Core::LogCategory::Renderer, Core::LogLevel::Error,
                             "Framebuffer {} is incomplete (status 0x{:x})", debugName, status);
            assert(false && "The framebuffer is incomplete");
        }

        return GLFramebuffer(framebufferID, colorTextureID, depthTextureID, width, height);
    }

    GLFramebuffer GLFramebuffer::CreateDisplay(int width, int height, std::string_view debugName, bool isHighDynamicRange)
    {
        assert(width > 0 && height > 0);

        const GLuint colorTextureID =
            CreateAttachmentTexture(isHighDynamicRange ? GL_RGBA16F : GL_RGBA8, width, height, GL_LINEAR);
        GLuint framebufferID = 0;
        glCreateFramebuffers(1, &framebufferID);
        glNamedFramebufferTexture(framebufferID, GL_COLOR_ATTACHMENT0, colorTextureID, 0);

        const std::string colorName = std::string(debugName) + " color";
        glObjectLabel(GL_FRAMEBUFFER, framebufferID, static_cast<GLsizei>(debugName.size()), debugName.data());
        glObjectLabel(GL_TEXTURE, colorTextureID, static_cast<GLsizei>(colorName.size()), colorName.data());

        const GLenum status = glCheckNamedFramebufferStatus(framebufferID, GL_FRAMEBUFFER);
        if (status != GL_FRAMEBUFFER_COMPLETE)
        {
            Core::Log::Write(Core::LogCategory::Renderer, Core::LogLevel::Error,
                             "Framebuffer {} is incomplete (status 0x{:x})", debugName, status);
            assert(false && "The framebuffer is incomplete");
        }

        // No depth texture: 0, which Release skips.
        return GLFramebuffer(framebufferID, colorTextureID, 0, width, height);
    }

    GLFramebuffer::GLFramebuffer(std::uint32_t framebufferID, std::uint32_t colorTextureID, std::uint32_t depthTextureID,
                                 int width, int height) noexcept
        : m_framebufferID(framebufferID)
        , m_colorTextureID(colorTextureID)
        , m_depthTextureID(depthTextureID)
        , m_width(width)
        , m_height(height)
    {}

    GLFramebuffer::GLFramebuffer(GLFramebuffer&& other) noexcept
        : m_framebufferID(std::exchange(other.m_framebufferID, 0))
        , m_colorTextureID(std::exchange(other.m_colorTextureID, 0))
        , m_depthTextureID(std::exchange(other.m_depthTextureID, 0))
        , m_width(other.m_width)
        , m_height(other.m_height)
    {}

    GLFramebuffer& GLFramebuffer::operator=(GLFramebuffer&& other) noexcept
    {
        if (this != &other)
        {
            Release();
            m_framebufferID = std::exchange(other.m_framebufferID, 0);
            m_colorTextureID = std::exchange(other.m_colorTextureID, 0);
            m_depthTextureID = std::exchange(other.m_depthTextureID, 0);
            m_width = other.m_width;
            m_height = other.m_height;
        }

        return *this;
    }

    GLFramebuffer::~GLFramebuffer()
    {
        Release();
    }

    void GLFramebuffer::Release() noexcept
    {
        // glDelete* functions ignore the ID 0, so a moved-from object needs no special check.
        glDeleteFramebuffers(1, &m_framebufferID);
        glDeleteTextures(1, &m_colorTextureID);
        glDeleteTextures(1, &m_depthTextureID);
    }

    void GLFramebuffer::BindDepthTexture(std::uint32_t unit) const
    {
        assert(m_depthTextureID != 0);
        glBindTextureUnit(unit, m_depthTextureID);
    }

    void GLFramebuffer::BindColorAsImage(std::uint32_t unit) const
    {
        glBindImageTexture(unit, m_colorTextureID, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA16F);
    }

    void GLFramebuffer::CopyColorFrom(std::uint32_t textureID) const
    {
        glCopyImageSubData(textureID, GL_TEXTURE_2D, 0, 0, 0, 0, m_colorTextureID, GL_TEXTURE_2D, 0, 0, 0, 0, m_width,
                           m_height, 1);
    }

    void GLFramebuffer::SwapColorTexture(std::uint32_t& textureID)
    {
        std::swap(m_colorTextureID, textureID);
        glNamedFramebufferTexture(m_framebufferID, GL_COLOR_ATTACHMENT0, m_colorTextureID, 0);
    }

    void GLFramebuffer::AttachSecondColorTexture(std::uint32_t textureID)
    {
        glNamedFramebufferTexture(m_framebufferID, GL_COLOR_ATTACHMENT1, textureID, 0);
    }

    void GLFramebuffer::DrawIntoSecondColorOnly(bool isSecondOnly)
    {
        // The outputs of a fragment shader (layout(location = N) out) go to the attachments listed here, the Nth to the
        // Nth: GL_NONE drops what a shader writes to location 0.
        const std::array<GLenum, 2> secondOnly{GL_NONE, GL_COLOR_ATTACHMENT1};
        const GLenum firstOnly = GL_COLOR_ATTACHMENT0;
        if (isSecondOnly)
            glNamedFramebufferDrawBuffers(m_framebufferID, 2, secondOnly.data());
        else
            glNamedFramebufferDrawBuffers(m_framebufferID, 1, &firstOnly);
    }

    void GLFramebuffer::DrawIntoBothColors()
    {
        const std::array<GLenum, 2> both{GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
        glNamedFramebufferDrawBuffers(m_framebufferID, 2, both.data());
    }

    void GLFramebuffer::CopyColorTo(std::uint32_t colorTextureID) const
    {
        glCopyImageSubData(m_colorTextureID, GL_TEXTURE_2D, 0, 0, 0, 0, colorTextureID, GL_TEXTURE_2D, 0, 0, 0, 0, m_width,
                           m_height, 1);
    }

    void GLFramebuffer::CopyTo(std::uint32_t colorTextureID, std::uint32_t depthTextureID) const
    {
        glCopyImageSubData(m_colorTextureID, GL_TEXTURE_2D, 0, 0, 0, 0, colorTextureID, GL_TEXTURE_2D, 0, 0, 0, 0, m_width,
                           m_height, 1);
        glCopyImageSubData(m_depthTextureID, GL_TEXTURE_2D, 0, 0, 0, 0, depthTextureID, GL_TEXTURE_2D, 0, 0, 0, 0, m_width,
                           m_height, 1);
    }

    void GLFramebuffer::BlitColorTo(const GLFramebuffer& target) const
    {
        glBlitNamedFramebuffer(m_framebufferID, target.m_framebufferID, 0, 0, m_width, m_height, 0, 0, target.m_width,
                               target.m_height, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    }

    void GLFramebuffer::CopyColorFromScreen() const
    {
        glBlitNamedFramebuffer(0, m_framebufferID, 0, 0, m_width, m_height, 0, 0, m_width, m_height, GL_COLOR_BUFFER_BIT,
                               GL_NEAREST);
    }

    void GLFramebuffer::Bind() const
    {
        glBindFramebuffer(GL_FRAMEBUFFER, m_framebufferID);
        glViewport(0, 0, m_width, m_height);
    }

    void GLFramebuffer::BindColorTexture(std::uint32_t unit) const
    {
        glBindTextureUnit(unit, m_colorTextureID);
    }

    void GLFramebuffer::BlitDepthTo(std::uint32_t targetID, int width, int height) const
    {
        // A blit copies a rectangle of one framebuffer into a rectangle of another, scaled to fit. Depths may only be
        // copied with GL_NEAREST (a depth blended between a wall and the sky far behind it would be a surface that is
        // nowhere), and only between depths of the same format.
        glBlitNamedFramebuffer(m_framebufferID, targetID, 0, 0, m_width, m_height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT,
                               GL_NEAREST);
    }

    int GLFramebuffer::GetWidth() const noexcept
    {
        return m_width;
    }

    int GLFramebuffer::GetHeight() const noexcept
    {
        return m_height;
    }
}
