#pragma once

#include "Core/Files/Image.h"

#include "Core/Files/Image.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <span>
#include <string>

namespace Abomination::Core
{
    struct Image;
}

namespace Abomination::Renderer
{
    // How a texture looks when it is drawn larger or smaller than its own size.
    enum class TextureFiltering
    {
        // Crisp square texels close up, the retro look of the level and the models (see CreateFromImage). The player may
        // have them smoothed (the option TEXTURE SMOOTHING, see GLTexture::SetSmoothed).
        Pixelated,

        // Texels blended smoothly at every size: text and interface icons, whose edges must stay soft, not stepped; and the
        // maps that light a surface (normals, roughness, heights), while its color stays crisp: a normal jumping from texel
        // to texel makes the highlights flicker when the camera moves.
        Smooth,
    };

    // What the numbers of a color texture mean, and so whether the GPU converts them when a shader reads them (see
    // Documentation/ARCHITECTURE.md, section 6, linear lighting).
    enum class TextureEncoding
    {
        // Colors as image files store them, in sRGB: the GPU turns them into linear values (proportional to the amount of
        // light) when a shader reads them, for free (GL_SRGB8_ALPHA8). The textures of the world, the models and the
        // effects, which are lit and blended in linear values.
        SRGB,

        // The numbers as they are, nothing converted (GL_RGBA8): maps that hold data, not colors (normals, roughness and
        // metalness, heights), and the game interface, which is drawn and blended in sRGB, the way its designer saw it.
        Raw,
    };

    // A 2D texture in video memory: a picture the fragment shader can read colors from.
    // It stores the picture itself and all its mipmap levels (smaller copies for distant surfaces), and uses
    // pixel-crisp filtering for the retro look (or smooth filtering, see TextureFiltering). The texture is deleted in the
    // destructor. Move-only.
    class GLTexture
    {
    public:
        // Uploads the pixels of the image to the GPU and generates the mipmap levels.
        [[nodiscard]] static GLTexture CreateFromImage(const Core::Image& image,
                                                       TextureFiltering filtering = TextureFiltering::Pixelated,
                                                       TextureEncoding encoding = TextureEncoding::SRGB);

        // Loads an image file and calls CreateFromImage(). Returns an error if the file cannot be loaded.
        [[nodiscard]] static std::expected<GLTexture, std::string> CreateFromFile(
            const std::filesystem::path& path, TextureFiltering filtering = TextureFiltering::Pixelated,
            TextureEncoding encoding = TextureEncoding::SRGB);

        // The lightmap of a level (see Renderer/Lightmap.h): size x size texels of light in the shared-exponent format
        // RGB9E5 (see Baking::PackRGB9E5), row by row, read smoothly (light changes gradually between luxels) and without
        // mipmap levels (the faces of the atlas would bleed into each other in the smaller ones).
        [[nodiscard]] static GLTexture CreateLightmap(std::span<const std::uint32_t> texels, int size);

        // The light of the fires of the faces of a level, laid out like its lightmap: size x size texels of 4 bytes (see
        // Baking::PackFireLight), the light of each of the four fires of a face in a channel, read the same way.
        [[nodiscard]] static GLTexture CreateFireLightmap(std::span<const std::uint32_t> texels, int size);

        // A grid of numbers of one byte each (0..255, read as 0..1), width x height, row by row, read smoothly and without
        // mipmap levels: the distances to the shores of the water and its cover from the sky (see World::ShoreDistances).
        [[nodiscard]] static GLTexture CreateByteGrid(std::span<const std::uint8_t> texels, int width, int height);

        // A 3D texture (a box of texels, read by a sampler3D) of width x height x depth texels of channelCount floats
        // (1 or 4), x changing fastest, then y, then z: the light probes of a level (see Renderer/LightProbeVolume.h).
        // Kept as half floats, read smoothly between the 8 nearest texels, without mipmap levels. No values (an empty span):
        // only the memory, for a compute shader to fill (see BindAsImage). Beyond the box the texels of its edge are read;
        // isTiled: the box repeats instead, for noise that is laid over the sky again and again (see CloudNoise.h), and
        // it has mipmap levels, each half the size of the one before, so noise seen from far away can be read blurred.
        [[nodiscard]] static GLTexture CreateVolume(std::span<const float> values, int width, int height, int depth,
                                                    int channelCount, bool isTiled = false);

        // A picture of everything around, for a compute shader to fill (see BindAsReadWriteImage): width x height texels
        // of four half floats, read smoothly, without mipmap levels. Along x it goes once around, so its right edge is
        // blended with its left one; beyond its top and bottom the texels of the edge are read. The clouds of the sky
        // (see Renderer::Clouds).
        [[nodiscard]] static GLTexture CreatePanorama(int width, int height);

        // A chain of levelCount pictures, the first width x height texels, each next one half as large (a mipmap chain
        // whose levels a compute shader fills one by one, see BindLevelAsImage): colors brighter than 1 (three small
        // floats, red and green of 11 bits, blue of 10, no alpha: half the memory of four half floats), read smoothly
        // within a level, the texels of the edge beyond it. The bloom (see Renderer::Bloom).
        [[nodiscard]] static GLTexture CreateColorChain(int width, int height, int levelCount);

        // A picture of width x height texels of four half floats (colors brighter than 1) for a compute shader to fill
        // (see BindAsReadWriteImage), the format of the picture of the scene: the motion blur writes into it, and it is
        // copied back into the scene (see Renderer::MotionBlur).
        [[nodiscard]] static GLTexture CreateColorImage(int width, int height);

        // A picture of width x height texels of two half floats, a motion on the screen per texel, for a compute shader
        // to fill (see BindAsMotionImage): half the memory of CreateColorImage (see Renderer::TemporalAntiAliasing).
        [[nodiscard]] static GLTexture CreateMotionImage(int width, int height);

        // A picture of width x height texels of one float, a depth per texel (0..1 of the depth buffer), for a compute shader
        // to fill (see BindAsDepthImage): the depth of the world kept for FSR 3 (see Renderer::TemporalAntiAliasing).
        [[nodiscard]] static GLTexture CreateDepthImage(int width, int height);

        GLTexture(const GLTexture&) = delete;
        GLTexture& operator=(const GLTexture&) = delete;

        GLTexture(GLTexture&& other) noexcept;
        GLTexture& operator=(GLTexture&& other) noexcept;

        ~GLTexture();

        // Connects the texture to a texture unit: a numbered slot a sampler in the shader reads from.
        // unit must match layout(binding = N) of the sampler2D in the shader.
        void Bind(std::uint32_t unit) const;

        // Draws a Pixelated texture smoothly from now on (true), or with its crisp texels again (false): only how it is
        // read changes, nothing is uploaded. A Smooth texture and those not made by CreateFromImage stay as they are.
        void SetSmoothed(bool isSmoothed) const;

        // Connects a volume of four half floats (see CreateVolume) to an image unit for a compute shader to write into:
        // unit must match layout(binding = N, rgba16f) of the image3D in the shader. All its layers, write only.
        void BindAsImage(std::uint32_t unit) const;

        // Connects a picture of four half floats (see CreatePanorama) to an image unit for a compute shader to read and
        // write: unit must match layout(binding = N, rgba16f) of the image2D in the shader.
        void BindAsReadWriteImage(std::uint32_t unit) const;

        // Binds a picture of CreateMotionImage to an image unit for a compute shader to write (rg16f).
        void BindAsMotionImage(std::uint32_t unit) const;

        // Binds a picture of CreateDepthImage to an image unit for a compute shader to write (r32f).
        void BindAsDepthImage(std::uint32_t unit) const;

        // Connects one level of a chain (see CreateColorChain) to an image unit for a compute shader to read and write:
        // unit must match layout(binding = N, r11f_g11f_b10f) of the image2D in the shader.
        void BindLevelAsImage(std::uint32_t unit, int level) const;

        // The name OpenGL knows the texture by, for a call that takes it directly (glCopyImageSubData).
        [[nodiscard]] std::uint32_t GetID() const noexcept { return m_textureID; }

        // Exchanges the OpenGL texture with textureID, one of the same size and format (the picture of a framebuffer, see
        // GLFramebuffer::SwapColorTexture): no texel is copied.
        void SwapID(std::uint32_t& textureID) noexcept { std::swap(m_textureID, textureID); }

        [[nodiscard]] int GetWidth() const noexcept;
        [[nodiscard]] int GetHeight() const noexcept;

        // Bytes of video memory the texture takes: all its mipmap levels, 4 bytes per texel. Only calls
        // CalculateVideoMemorySize with the size of this texture: the formula itself lives there because a GLTexture
        // cannot be created without an OpenGL context, so a method of the object could not be tested.
        [[nodiscard]] std::size_t GetVideoMemorySize() const noexcept;

        // Bytes of video memory a texture of this size takes with all its mipmap levels. Needs no OpenGL, so it can be
        // tested and used for estimates before a texture is created.
        [[nodiscard]] static std::size_t CalculateVideoMemorySize(int width, int height) noexcept;

        // Whether the picture cuts shapes out of its surface: some texel is transparent enough that the shaders drop it
        // (alpha below CutOutAlpha, as AlphaCutoff in Lit.frag and ShadowDepth.frag). Known since CreateFromImage looked
        // at every texel. A shadow map draws a surface without cut-outs with a shader that reads no texture (see
        // ShadowDepthOpaque.frag): without a discard the GPU can drop hidden pixels before it runs the shader at all.
        [[nodiscard]] bool HasCutOuts() const noexcept { return m_hasCutOuts; }

        // The alpha (0..255) below which a texel is cut out: 0.5 of the shaders, rounded up.
        static constexpr std::uint8_t CutOutAlpha = 128;

        // Whether some texel of the image has an alpha below CutOutAlpha. Needs no OpenGL, so it can be tested.
        [[nodiscard]] static bool FindCutOuts(const Core::Image& image) noexcept;

    private:
        GLTexture(std::uint32_t textureID, int width, int height) noexcept;

        // 0 means "no texture" (a moved-from object).
        std::uint32_t m_textureID = 0;
        int m_width = 0;
        int m_height = 0;
        bool m_hasCutOuts = false;
        // Created as TextureFiltering::Pixelated (see SetSmoothed).
        bool m_isPixelated = false;
    };
}
