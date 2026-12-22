#pragma once

#include <cstdint>
#include <string_view>

namespace Abomination::Renderer
{
    // A framebuffer: a picture in video memory that OpenGL draws into instead of the screen. This one is made for the 3D
    // scene and has two textures (its "attachments"):
    //   - color, GL_RGBA16F: four 16-bit floating-point numbers per pixel, so a pixel brighter than 1.0 (a flame five
    //     times brighter than a white wall) keeps its value instead of being cut to 1.0 like on the 8-bit screen
    //     (HDR, high dynamic range);
    //   - depth, GL_DEPTH_COMPONENT32F: how far the closest surface of every pixel is, for the depth test, like the depth
    //     buffer of the screen. A texture, not a hidden buffer, so later passes can read it (SSAO, soft particles).
    // Both are deleted in the destructor. Move-only.
    class GLFramebuffer
    {
    public:
        // A framebuffer of width x height pixels (both greater than 0). debugName is shown by RenderDoc.
        [[nodiscard]] static GLFramebuffer Create(int width, int height, std::string_view debugName);

        // A framebuffer of the picture as the screen shows it: one color texture of four 8-bit numbers 0..1 per pixel
        // (like the screen itself), read smoothly, and no depth. What Present writes for FXAA (see SceneFramebuffer).
        // isHighDynamicRange: four half floats instead, linear values that may be brighter than 1 (the scene stretched over
        // the screen by FSR 3, see SceneFramebuffer::SwapUpscaledColor).
        [[nodiscard]] static GLFramebuffer CreateDisplay(int width, int height, std::string_view debugName,
                                                         bool isHighDynamicRange = false);

        GLFramebuffer(const GLFramebuffer&) = delete;
        GLFramebuffer& operator=(const GLFramebuffer&) = delete;

        GLFramebuffer(GLFramebuffer&& other) noexcept;
        GLFramebuffer& operator=(GLFramebuffer&& other) noexcept;

        ~GLFramebuffer();

        // Draws go into this framebuffer from now on, over its whole size (the viewport is set to it).
        void Bind() const;

        // Connects the color texture to a texture unit, for a shader that reads the picture (see layout(binding = N)).
        void BindColorTexture(std::uint32_t unit) const;

        // The same for the depth texture (only a framebuffer made by Create has one).
        void BindDepthTexture(std::uint32_t unit) const;

        // Connects the color texture to an image unit for reading and writing (four half floats), for a compute shader that
        // adds to the picture in place (see SunShafts).
        void BindColorAsImage(std::uint32_t unit) const;

        // Overwrites the color texture with a picture of the same size and format (GL_RGBA16F), texel for texel.
        void CopyColorFrom(std::uint32_t textureID) const;

        // Exchanges the color texture with textureID, one of the same size and format: from now on it is drawn into and
        // read as the color of this framebuffer, and textureID is the old one. No texel is copied.
        void SwapColorTexture(std::uint32_t& textureID);

        // A second color texture (attachment 1), owned by the caller, or none (0); and which of the two the draws write:
        // the first only (the default), the second only or both (see SceneFramebuffer::BeginObjectMotion).
        void AttachSecondColorTexture(std::uint32_t textureID);
        void DrawIntoSecondColorOnly(bool isSecondOnly);
        void DrawIntoBothColors();

        // Copies the colors and the depths into two textures of the same size and formats (RGBA16F, DEPTH_COMPONENT32F).
        void CopyTo(std::uint32_t colorTextureID, std::uint32_t depthTextureID) const;
        void CopyColorTo(std::uint32_t colorTextureID) const;

        // Writes the colors over the whole of target, stretched or shrunk to its size and blended smoothly (a blit).
        void BlitColorTo(const GLFramebuffer& target) const;

        // Overwrites the colors with the screen (framebuffer 0, what has been drawn into its back buffer so far), from its
        // bottom left corner: the screen as large as this framebuffer.
        void CopyColorFromScreen() const;

        // Writes the depths over the whole depth of the framebuffer targetID (width x height, DEPTH_COMPONENT32F as these),
        // shrunk or stretched to its size: every pixel takes the depth of the nearest one here, none blended.
        void BlitDepthTo(std::uint32_t targetID, int width, int height) const;

        [[nodiscard]] int GetWidth() const noexcept;
        [[nodiscard]] int GetHeight() const noexcept;

    private:
        GLFramebuffer(std::uint32_t framebufferID, std::uint32_t colorTextureID, std::uint32_t depthTextureID, int width,
                      int height) noexcept;

        // Deletes the OpenGL objects (nothing for 0, a moved-from object).
        void Release() noexcept;

        std::uint32_t m_framebufferID = 0;
        std::uint32_t m_colorTextureID = 0;
        std::uint32_t m_depthTextureID = 0;
        int m_width = 0;
        int m_height = 0;
    };
}
