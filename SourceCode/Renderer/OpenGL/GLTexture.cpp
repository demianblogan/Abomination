#include "Renderer/OpenGL/GLTexture.h"

#include "Core/Files/Image.h"
#include "Renderer/OpenGL/CutOutMipmaps.h"

#include <glad/gl.h>

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // How many mipmap levels a texture of this size has: the full picture, then half the size, a quarter, ...
        // down to 1x1. For 64x64: 64, 32, 16, 8, 4, 2, 1 - that is 7 levels.
        // std::bit_width(64) is 7: the number of bits needed to write 64 in binary (1000000).
        GLsizei CalculateMipmapLevelCount(int width, int height)
        {
            const auto largestSide = static_cast<unsigned int>(std::max(width, height));

            return static_cast<GLsizei>(std::bit_width(largestSide));
        }

        // Filtering decides the color when a texel (a pixel of the texture) does not match a screen pixel 1:1.
        //   Magnification - the texture is close and one texel covers many screen pixels.
        //     GL_NEAREST takes the nearest texel: crisp square pixels, the look of Quake and other retro games.
        //     (GL_LINEAR would blend 4 texels and make the texture blurry.)
        //   Minification - the texture is far and many texels fall into one screen pixel.
        //     GL_NEAREST_MIPMAP_LINEAR takes the nearest texel on the two mipmap levels closest to the needed size
        //     and blends between those levels. Distant surfaces stay calm instead of flickering, and still crisp.
        // Smooth filtering blends the 4 nearest texels (GL_LINEAR) on the two closest mipmap levels and between them
        // (GL_LINEAR_MIPMAP_LINEAR, "trilinear"): text stays soft-edged at any size.
        void SetFiltering(GLuint textureID, bool isSmooth)
        {
            glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, isSmooth ? GL_LINEAR : GL_NEAREST);
            glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER,
                                isSmooth ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR);
        }
    }

    GLTexture GLTexture::CreateFromImage(const Core::Image& image, TextureFiltering filtering, TextureEncoding encoding)
    {
        // A texture of 0 texels is an OpenGL error, and fewer pixels than the size promises would be read past their end.
        assert(image.width > 0 && image.height > 0);
        assert(image.pixels.size() == static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) *
                                          Core::ImageChannelCount);

        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &textureID);

        // Immutable storage for all mipmap levels at once: the format and the size cannot change later.
        // Both formats store 4 channels of 8 bits each, the same layout as Core::Image. GL_SRGB8_ALPHA8 also tells the GPU
        // that red, green and blue are sRGB: it converts them into linear values when a shader reads the texture (alpha
        // is never converted), and makes the smaller mipmap levels in linear values, so they are not too dark.
        const GLenum format = encoding == TextureEncoding::SRGB ? GL_SRGB8_ALPHA8 : GL_RGBA8;
        const GLsizei mipmapLevelCount = CalculateMipmapLevelCount(image.width, image.height);
        glTextureStorage2D(textureID, mipmapLevelCount, format, image.width, image.height);

        // Copy the pixels into level 0 (the full-size picture). GL_RGBA + GL_UNSIGNED_BYTE describe our data in memory.
        // The empty texels of a color get the color of their neighbours, for when it is smoothed (see FillEmptyTexels);
        // not those of the interface (Raw): its colors are multiplied by their alpha, a color without alpha would glow.
        const bool hasCutOuts = FindCutOuts(image);
        const bool areEmptyTexelsFilled = hasCutOuts && encoding == TextureEncoding::SRGB;
        std::vector<std::uint8_t> filledPixels;
        if (areEmptyTexelsFilled)
        {
            filledPixels = image.pixels;
            FillEmptyTexels(filledPixels, image.width, image.height);
        }
        glTextureSubImage2D(textureID, 0, 0, 0, image.width, image.height, GL_RGBA, GL_UNSIGNED_BYTE,
                            areEmptyTexelsFilled ? filledPixels.data() : image.pixels.data());

        // Fill all smaller levels by repeatedly halving the picture. A texture with cut-out texels gets levels made on the
        // CPU that keep as many texels as the picture (see CutOutMipmaps.h): the GPU's own would thin the grass away.
        if (hasCutOuts)
        {
            std::vector<MipmapLevel> levels = MakeCutOutMipmaps(image, encoding == TextureEncoding::SRGB, CutOutAlpha);
            for (std::size_t level = 0; level < levels.size() && static_cast<GLsizei>(level) + 1 < mipmapLevelCount; ++level)
            {
                if (areEmptyTexelsFilled)
                    FillEmptyTexels(levels[level].pixels, levels[level].width, levels[level].height);
                glTextureSubImage2D(textureID, static_cast<GLint>(level) + 1, 0, 0, levels[level].width,
                                    levels[level].height, GL_RGBA, GL_UNSIGNED_BYTE, levels[level].pixels.data());
            }
        }
        else
            glGenerateTextureMipmap(textureID);

        SetFiltering(textureID, filtering == TextureFiltering::Smooth);

        // Texture coordinates outside 0-1 repeat the texture (like tiles), which walls and floors of levels need.
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_REPEAT);

        GLTexture texture(textureID, image.width, image.height);
        texture.m_hasCutOuts = hasCutOuts;
        texture.m_isPixelated = filtering == TextureFiltering::Pixelated;
        return texture;
    }

    void GLTexture::SetSmoothed(bool isSmoothed) const
    {
        if (m_isPixelated)
            SetFiltering(m_textureID, isSmoothed);
    }

    bool GLTexture::FindCutOuts(const Core::Image& image) noexcept
    {
        // The pixels are red, green, blue, alpha, one byte each: every fourth byte from the fourth is an alpha.
        constexpr auto Step = static_cast<std::size_t>(Core::ImageChannelCount);
        for (std::size_t index = Step - 1; index < image.pixels.size(); index += Step)
            if (image.pixels[index] < CutOutAlpha)
                return true;
        return false;
    }

    std::expected<GLTexture, std::string> GLTexture::CreateFromFile(const std::filesystem::path& path,
                                                                 TextureFiltering filtering, TextureEncoding encoding)
    {
        const std::expected<Core::Image, std::string> image = Core::LoadImageFile(path);
        if (!image.has_value())
            return std::unexpected(image.error());

        return CreateFromImage(*image, filtering, encoding);
    }

    GLTexture GLTexture::CreateLightmap(std::span<const std::uint32_t> texels, int size)
    {
        assert(size > 0 && texels.size() == static_cast<std::size_t>(size) * static_cast<std::size_t>(size));

        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &textureID);

        // GL_RGB9_E5: three numbers of 9 bits that share one exponent of 5 bits, 4 bytes a texel. Light needs values above
        // 1 (a torch close by), which 8 bits per channel cannot hold; half floats would take twice as much memory.
        // GL_UNSIGNED_INT_5_9_9_9_REV says the data is packed the same way, red in the lowest bits.
        glTextureStorage2D(textureID, 1, GL_RGB9_E5, size, size);
        glTextureSubImage2D(textureID, 0, 0, 0, size, size, GL_RGB, GL_UNSIGNED_INT_5_9_9_9_REV, texels.data());

        // Blended between the 4 nearest luxels: a luxel is 12.5 cm, and light stepping from square to square would show them.
        glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        return GLTexture(textureID, size, size);
    }

    GLTexture GLTexture::CreateByteGrid(std::span<const std::uint8_t> texels, int width, int height)
    {
        assert(width > 0 && height > 0 && texels.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height));

        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &textureID);
        glTextureStorage2D(textureID, 1, GL_R8, width, height);

        // OpenGL expects every row to start at a multiple of 4 bytes by default; these rows are packed one after another.
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTextureSubImage2D(textureID, 0, 0, 0, width, height, GL_RED, GL_UNSIGNED_BYTE, texels.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

        glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        return GLTexture(textureID, width, height);
    }

    GLTexture GLTexture::CreateFireLightmap(std::span<const std::uint32_t> texels, int size)
    {
        assert(size > 0 && texels.size() == static_cast<std::size_t>(size) * static_cast<std::size_t>(size));

        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &textureID);

        // GL_RGBA8: four bytes, read as 0..1 (the square roots of the light, see Baking::PackFireLight). Linear, not sRGB:
        // they are numbers, not colors. GL_UNSIGNED_BYTE reads them in the order of memory: red is the lowest byte of the
        // number on a little-endian processor.
        glTextureStorage2D(textureID, 1, GL_RGBA8, size, size);
        glTextureSubImage2D(textureID, 0, 0, 0, size, size, GL_RGBA, GL_UNSIGNED_BYTE, texels.data());

        // As the lightmap: blended between the 4 nearest luxels, no mipmap levels.
        glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        return GLTexture(textureID, size, size);
    }

    GLTexture GLTexture::CreateVolume(std::span<const float> values, int width, int height, int depth, int channelCount,
                                      bool isTiled)
    {
        assert(width > 0 && height > 0 && depth > 0 && (channelCount == 1 || channelCount == 4));
        assert(values.empty() || values.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height) *
                                    static_cast<std::size_t>(depth) * static_cast<std::size_t>(channelCount));

        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_3D, 1, &textureID);

        // Half floats (2 bytes a number): the light of a probe may be above 1 and its direction part negative, which
        // 8 bits cannot hold. The floats given are turned into half floats by OpenGL.
        // A tiled box gets all its mipmap levels, down to one texel: a size of 64 has 7 (64, 32, ..., 1).
        int levelCount = 1;
        if (isTiled)
            for (int size = std::max({width, height, depth}); size > 1; size /= 2)
                ++levelCount;
        const bool isOneChannel = channelCount == 1;
        glTextureStorage3D(textureID, levelCount, isOneChannel ? GL_R16F : GL_RGBA16F, width, height, depth);
        if (!values.empty())
            glTextureSubImage3D(textureID, 0, 0, 0, 0, width, height, depth, isOneChannel ? GL_RED : GL_RGBA, GL_FLOAT,
                                values.data());
        if (isTiled && !values.empty())
            glGenerateTextureMipmap(textureID);

        // Blended between the 8 probes around a point (trilinear filtering in the box), so the light changes smoothly
        // as a model walks from probe to probe. Beyond the box the probes of its edge are used (or the box repeats).
        const GLint wrap = isTiled ? GL_REPEAT : GL_CLAMP_TO_EDGE;
        glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, isTiled ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, wrap);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, wrap);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_R, wrap);

        return GLTexture(textureID, width, height);
    }

    GLTexture GLTexture::CreatePanorama(int width, int height)
    {
        assert(width > 0 && height > 0);

        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &textureID);
        glTextureStorage2D(textureID, 1, GL_RGBA16F, width, height);

        // GL_REPEAT along x: the texel left of the first one is the last one, so the seam where the circle closes is
        // blended like any other place.
        glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        return GLTexture(textureID, width, height);
    }

    GLTexture GLTexture::CreateColorChain(int width, int height, int levelCount)
    {
        assert(width > 0 && height > 0 && levelCount > 0);

        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &textureID);
        glTextureStorage2D(textureID, levelCount, GL_R11F_G11F_B10F, width, height);

        // Smooth within a level; between levels the nearest one, though the shaders always name the level they read
        // (textureLod). Without a mipmap filter only level 0 could be read at all.
        glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        return GLTexture(textureID, width, height);
    }

    GLTexture GLTexture::CreateColorImage(int width, int height)
    {
        assert(width > 0 && height > 0);

        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &textureID);
        glTextureStorage2D(textureID, 1, GL_RGBA16F, width, height);
        glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        return GLTexture(textureID, width, height);
    }

    GLTexture GLTexture::CreateMotionImage(int width, int height)
    {
        assert(width > 0 && height > 0);

        // Read texel by texel (texelFetch), never between them: no smoothing.
        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &textureID);
        glTextureStorage2D(textureID, 1, GL_RG16F, width, height);
        glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        return GLTexture(textureID, width, height);
    }

    GLTexture GLTexture::CreateDepthImage(int width, int height)
    {
        assert(width > 0 && height > 0);

        // Read texel by texel (texelFetch), never between them: a depth blended between two surfaces is on neither.
        GLuint textureID = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &textureID);
        glTextureStorage2D(textureID, 1, GL_R32F, width, height);
        glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        return GLTexture(textureID, width, height);
    }

    GLTexture::GLTexture(std::uint32_t textureID, int width, int height) noexcept
        : m_textureID(textureID)
        , m_width(width)
        , m_height(height)
    {}

    GLTexture::GLTexture(GLTexture&& other) noexcept
        : m_textureID(std::exchange(other.m_textureID, 0))
        , m_width(other.m_width)
        , m_height(other.m_height)
        , m_hasCutOuts(other.m_hasCutOuts)
        , m_isPixelated(other.m_isPixelated)
    {}

    GLTexture& GLTexture::operator=(GLTexture&& other) noexcept
    {
        if (this != &other)
        {
            // glDelete* functions ignore the ID 0, so a moved-from object needs no special check.
            glDeleteTextures(1, &m_textureID);
            m_textureID = std::exchange(other.m_textureID, 0);
            m_width = other.m_width;
            m_height = other.m_height;
            m_hasCutOuts = other.m_hasCutOuts;
            m_isPixelated = other.m_isPixelated;
        }

        return *this;
    }

    GLTexture::~GLTexture()
    {
        glDeleteTextures(1, &m_textureID);
    }

    void GLTexture::Bind(std::uint32_t unit) const
    {
        // Direct State Access: one call instead of glActiveTexture(GL_TEXTURE0 + unit) + glBindTexture(GL_TEXTURE_2D, id).
        glBindTextureUnit(unit, m_textureID);
    }

    void GLTexture::BindAsImage(std::uint32_t unit) const
    {
        // Level 0, layered (GL_TRUE: every layer of the volume, not one of them), write only, as four half floats.
        glBindImageTexture(unit, m_textureID, 0, GL_TRUE, 0, GL_WRITE_ONLY, GL_RGBA16F);
    }

    void GLTexture::BindAsReadWriteImage(std::uint32_t unit) const
    {
        // Level 0, not layered (a 2D picture has one layer), read and write, as four half floats.
        glBindImageTexture(unit, m_textureID, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA16F);
    }

    void GLTexture::BindAsMotionImage(std::uint32_t unit) const
    {
        // Level 0, not layered, write only, as two half floats.
        glBindImageTexture(unit, m_textureID, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RG16F);
    }

    void GLTexture::BindAsDepthImage(std::uint32_t unit) const
    {
        glBindImageTexture(unit, m_textureID, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R32F);
    }

    void GLTexture::BindLevelAsImage(std::uint32_t unit, int level) const
    {
        // That level, not layered, read and write, as the three small floats of the chain.
        glBindImageTexture(unit, m_textureID, level, GL_FALSE, 0, GL_READ_WRITE, GL_R11F_G11F_B10F);
    }

    int GLTexture::GetWidth() const noexcept
    {
        return m_width;
    }

    int GLTexture::GetHeight() const noexcept
    {
        return m_height;
    }

    std::size_t GLTexture::GetVideoMemorySize() const noexcept
    {
        return CalculateVideoMemorySize(m_width, m_height);
    }

    std::size_t GLTexture::CalculateVideoMemorySize(int width, int height) noexcept
    {
        // Every mipmap level is half the size of the previous one (at least 1 texel); GL_RGBA8 takes 4 bytes per texel.
        // For 64x64: 64*64 + 32*32 + 16*16 + 8*8 + 4*4 + 2*2 + 1*1 = 5461 texels = 21844 bytes, about 4/3 of level 0.
        constexpr std::size_t BytesPerTexel = 4;

        std::size_t texelCount = 0;
        const int mipmapLevelCount = CalculateMipmapLevelCount(width, height);
        for (int level = 0; level < mipmapLevelCount; ++level)
        {
            // width >> level is width / 2^level: the size of this level.
            const auto levelWidth = static_cast<std::size_t>(std::max(width >> level, 1));
            const auto levelHeight = static_cast<std::size_t>(std::max(height >> level, 1));
            texelCount += levelWidth * levelHeight;
        }

        return texelCount * BytesPerTexel;
    }
}
