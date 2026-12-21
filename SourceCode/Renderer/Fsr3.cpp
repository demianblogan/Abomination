#include "Renderer/Fsr3.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/SceneFramebuffer.h"

#include <glad/gl.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

namespace Abomination::Renderer
{
    namespace
    {
        // Most passes work on tiles of 8 x 8 pixels; RCAS on 16 x 16 (64 threads, 4 pixels each); the single pass
        // downsampler (SPD) on tiles of 64 x 64.
        constexpr int TileSize = 8;
        constexpr int RcasTileSize = 16;
        constexpr int SpdTileSize = 64;

        // The names of the timed parts of Dispatch, in their order (see Fsr3::SetPassTiming): the clears of every frame,
        // then the passes.
        constexpr std::array<std::string_view, 9> PassNames = {
            "Clears",          "Prepare inputs",    "Luma pyramid",     "Shading change pyramid", "Shading change",
            "Prepare reactivity", "Luma instability", "Accumulate",     "RCAS",
        };

        // Texels of the table of Lanczos weights (AMD's lanczos2LutWidth).
        constexpr int LanczosTableWidth = 128;

        // The bindings of the storage buffers, the same in every pass (see ffx_fsr3upscaler_callbacks_gl.h and the passes).
        constexpr GLuint SpdCounterBinding = 0;
        constexpr GLuint FrameInfoBinding = 1;
        // The uniform buffers: the main constants, then the second ones of a pass (SPD or RCAS).
        constexpr GLuint ConstantsBinding = 0;
        constexpr GLuint SecondConstantsBinding = 1;

        // The highest texture unit a pass reads from, +1: the units the sampler is bound to and taken off again.
        constexpr GLuint TextureUnitCount = 9;

        // cbFSR3Upscaler of the shaders, byte for byte: std140 lays these out as C++ does (every pair of 4-byte values
        // 8-aligned and the vec4 16-aligned, which their order already gives). The names are AMD's (Fsr3UpscalerConstants).
        struct Constants
        {
            std::int32_t renderSize[2];
            std::int32_t previousFrameRenderSize[2];
            std::int32_t upscaleSize[2];
            std::int32_t previousFrameUpscaleSize[2];
            std::int32_t maxRenderSize[2];
            std::int32_t maxUpscaleSize[2];
            float deviceToViewDepth[4];
            float jitterOffset[2];
            float previousFrameJitterOffset[2];
            float motionVectorScale[2];
            float downscaleFactor[2];
            float motionVectorJitterCancellation[2];
            float tanHalfFOV;
            float jitterPhaseCount;
            float deltaTime;
            float deltaPreExposure;
            float viewSpaceToMetersFactor;
            float frameIndex;
            float velocityFactor;
            float reactivenessScale;
            float shadingChangeScale;
            float accumulationAddedPerFrame;
            float minDisocclusionAccumulation;
        };
        static_assert(sizeof(Constants) == 148);

        // cbSPD and cbRCAS.
        struct SpdConstants
        {
            std::uint32_t mips;
            std::uint32_t numWorkGroups;
            std::uint32_t workGroupOffset[2];
            std::uint32_t renderSize[2];
        };
        struct RcasConstants
        {
            std::uint32_t rcasConfig[4];
        };

        // The frame info right after a reset (AMD's "Clear Frame Info"): no exposure measured yet (-1), its scale 1.
        constexpr std::array<float, 4> ResetFrameInfo{-1.0f, 1.0f, 0.0f, 0.0f};

        float CalculateHalton(std::uint32_t index, std::uint32_t base) noexcept
        {
            float result = 0.0f;
            float fraction = 1.0f;
            while (index > 0)
            {
                fraction /= static_cast<float>(base);
                result += fraction * static_cast<float>(index % base);
                index /= base;
            }
            return result;
        }

        // The Lanczos 2 window: sinc(x) * sinc(x / 2), 1 at 0, 0 from 2 on.
        float CalculateLanczos2(float x) noexcept
        {
            constexpr float Pi = std::numbers::pi_v<float>;
            if (std::abs(x) < 1e-6f)
                return 1.0f;
            return std::sin(Pi * x) / (Pi * x) * (std::sin(0.5f * Pi * x) / (0.5f * Pi * x));
        }

        // A half float packed into the low 16 bits, as packHalf2x16 does (for the second word of the RCAS constants).
        std::uint32_t PackHalf(float value) noexcept
        {
            const std::uint32_t bits = std::bit_cast<std::uint32_t>(value);
            const std::uint32_t sign = (bits >> 16) & 0x8000u;
            const int exponent = static_cast<int>((bits >> 23) & 0xFFu) - 127 + 15;
            if (exponent <= 0)
                return sign;
            if (exponent >= 31)
                return sign | 0x7C00u;
            return sign | (static_cast<std::uint32_t>(exponent) << 10) | ((bits >> 13) & 0x3FFu);
        }

        int CountGroups(int size, int tileSize) noexcept
        {
            return (size + tileSize - 1) / tileSize;
        }

        void Upload(GLBuffer& buffer, const auto& value)
        {
            buffer.Update(std::as_bytes(std::span(&value, 1)));
        }

        // After a pass, before the next: what it wrote into images and storage buffers is seen by the texture fetches,
        // image loads and buffer reads of the next.
        void WaitForPass()
        {
            glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);
        }
    }

    // --- Texture ---------------------------------------------------------------------------------------------------------

    Fsr3::Texture::Texture(std::uint32_t internalFormat, int width, int height, int levelCount)
        : m_internalFormat(internalFormat), m_levelCount(levelCount)
    {
        glCreateTextures(GL_TEXTURE_2D, 1, &m_textureID);
        glTextureStorage2D(m_textureID, levelCount, internalFormat, std::max(width, 1), std::max(height, 1));
        // Integer textures must be filtered with "nearest" to be complete (otherwise texelFetch returns 0); the others get
        // the sampler of FSR anyway.
        glTextureParameteri(m_textureID, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(m_textureID, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTextureParameteri(m_textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(m_textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    Fsr3::Texture::Texture(Texture&& other) noexcept
        : m_textureID(std::exchange(other.m_textureID, 0)), m_internalFormat(other.m_internalFormat),
          m_levelCount(other.m_levelCount)
    {}

    Fsr3::Texture& Fsr3::Texture::operator=(Texture&& other) noexcept
    {
        if (this != &other)
        {
            glDeleteTextures(1, &m_textureID);
            m_textureID = std::exchange(other.m_textureID, 0);
            m_internalFormat = other.m_internalFormat;
            m_levelCount = other.m_levelCount;
        }
        return *this;
    }

    Fsr3::Texture::~Texture()
    {
        glDeleteTextures(1, &m_textureID);
    }

    // --- Sampler ---------------------------------------------------------------------------------------------------------

    Fsr3::Sampler::Sampler()
    {
        glCreateSamplers(1, &m_samplerID);
        glSamplerParameteri(m_samplerID, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glSamplerParameteri(m_samplerID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glSamplerParameteri(m_samplerID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glSamplerParameteri(m_samplerID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    Fsr3::Sampler::Sampler(Sampler&& other) noexcept : m_samplerID(std::exchange(other.m_samplerID, 0)) {}

    Fsr3::Sampler& Fsr3::Sampler::operator=(Sampler&& other) noexcept
    {
        if (this != &other)
        {
            glDeleteSamplers(1, &m_samplerID);
            m_samplerID = std::exchange(other.m_samplerID, 0);
        }
        return *this;
    }

    Fsr3::Sampler::~Sampler()
    {
        glDeleteSamplers(1, &m_samplerID);
    }

    // --- Fsr3 ------------------------------------------------------------------------------------------------------------

    int Fsr3::CalculateJitterPhaseCount(int renderWidth, int displayWidth) noexcept
    {
        constexpr float BasePhaseCount = 8.0f;
        const float scale = static_cast<float>(displayWidth) / static_cast<float>(std::max(renderWidth, 1));
        return static_cast<int>(BasePhaseCount * scale * scale);
    }

    glm::vec2 Fsr3::CalculateJitter(std::uint32_t frameIndex, int phaseCount) noexcept
    {
        const std::uint32_t index = frameIndex % static_cast<std::uint32_t>(std::max(phaseCount, 1)) + 1;
        return {CalculateHalton(index, 2) - 0.5f, CalculateHalton(index, 3) - 0.5f};
    }

    float Fsr3::CalculateMipBias(int renderWidth, int displayWidth) noexcept
    {
        return std::log2(static_cast<float>(renderWidth) / static_cast<float>(displayWidth)) - 1.0f;
    }

    glm::vec4 Fsr3::CalculateDeviceToViewDepth(float nearPlane, float farPlane, float verticalFOV, float aspectRatio) noexcept
    {
        // setupDeviceDepthToViewSpaceDepthParams, not reversed, not infinite. The depth of a point at the distance z is
        // depth = f / (f - n) - f * n / ((f - n) * z), so z = (-f * n / (f - n)) / (depth - f / (f - n)): x and y below.
        const float n = std::min(nearPlane, farPlane);
        const float f = std::max(nearPlane, farPlane);
        const float q = f / (n - f);
        // z and w: from -1..1 of the screen to view space at the distance 1, 1 / a and 1 / b of the projection matrix.
        const float cotangentHalfFOV = std::cos(0.5f * verticalFOV) / std::sin(0.5f * verticalFOV);
        const float a = cotangentHalfFOV / aspectRatio;
        const float b = cotangentHalfFOV;
        return {-q, q * n, 1.0f / a, 1.0f / b};
    }

    std::expected<Fsr3, std::string> Fsr3::Create(const std::filesystem::path& shadersDirectory)
    {
        // The passes include the headers of the FidelityFX folder by names inside it.
        const std::filesystem::path fsrDirectory = shadersDirectory / "Fsr3";
        const std::array<std::filesystem::path, 1> includeDirectories{shadersDirectory / "FidelityFX"};
        std::string errors;
        auto compile = [&](const char* fileName, std::span<const std::string> defines = {}) -> std::optional<GLShaderProgram>
        {
            std::expected<GLShaderProgram, std::string> program =
                GLShaderProgram::CreateComputeFromFile(fsrDirectory / fileName, includeDirectories, defines);
            if (program.has_value())
                return std::move(*program);
            errors += program.error() + "\n";
            return std::nullopt;
        };
        const std::array<std::string, 1> sharpened{"FFX_FSR3UPSCALER_OPTION_APPLY_SHARPENING 1"};
        std::optional<GLShaderProgram> prepareInputs = compile("Fsr3PrepareInputs.comp");
        std::optional<GLShaderProgram> lumaPyramid = compile("Fsr3LumaPyramid.comp");
        std::optional<GLShaderProgram> shadingChangePyramid = compile("Fsr3ShadingChangePyramid.comp");
        std::optional<GLShaderProgram> shadingChange = compile("Fsr3ShadingChange.comp");
        std::optional<GLShaderProgram> prepareReactivity = compile("Fsr3PrepareReactivity.comp");
        std::optional<GLShaderProgram> lumaInstability = compile("Fsr3LumaInstability.comp");
        std::optional<GLShaderProgram> accumulate = compile("Fsr3Accumulate.comp");
        std::optional<GLShaderProgram> accumulateSharpened = compile("Fsr3Accumulate.comp", sharpened);
        std::optional<GLShaderProgram> rcas = compile("Fsr3Rcas.comp");
        std::optional<GLShaderProgram> generateReactive = compile("Fsr3GenerateReactive.comp");
        if (!errors.empty())
            return std::unexpected(errors);

        Programs programs{std::move(*prepareInputs), std::move(*lumaPyramid), std::move(*shadingChangePyramid),
                          std::move(*shadingChange), std::move(*prepareReactivity), std::move(*lumaInstability),
                          std::move(*accumulate), std::move(*accumulateSharpened), std::move(*rcas),
                          std::move(*generateReactive)};

        // The Lanczos weights over 0..2 in 128 steps, as 16-bit fractions of -1..1 (r16 snorm).
        std::array<std::int16_t, LanczosTableWidth> lanczosWeights{};
        for (int index = 0; index < LanczosTableWidth; ++index)
        {
            const float x = 2.0f * static_cast<float>(index) / static_cast<float>(LanczosTableWidth - 1);
            lanczosWeights[static_cast<std::size_t>(index)] =
                static_cast<std::int16_t>(std::round(CalculateLanczos2(x) * 32767.0f));
        }
        Texture lanczosTable(GL_R16_SNORM, LanczosTableWidth, 1);
        glTextureSubImage2D(lanczosTable.GetID(), 0, 0, 0, LanczosTableWidth, 1, GL_RED, GL_SHORT, lanczosWeights.data());

        Texture defaultReactivity(GL_R8, 1, 1);
        const std::uint8_t noReactivity = 0;
        glTextureSubImage2D(defaultReactivity.GetID(), 0, 0, 0, 1, 1, GL_RED, GL_UNSIGNED_BYTE, &noReactivity);
        // An exposure of 0 means "1" to the shaders (see Exposure() in the callbacks).
        Texture defaultExposure(GL_RG32F, 1, 1);
        const std::array<float, 2> noExposure{0.0f, 0.0f};
        glTextureSubImage2D(defaultExposure.GetID(), 0, 0, 0, 1, 1, GL_RG, GL_FLOAT, noExposure.data());

        return Fsr3(std::move(programs), std::move(lanczosTable), std::move(defaultReactivity), std::move(defaultExposure),
                    Sampler(), GLBuffer::CreateDynamic(sizeof(Constants)), GLBuffer::CreateDynamic(sizeof(SpdConstants)),
                    GLBuffer::CreateDynamic(sizeof(RcasConstants)), GLBuffer::CreateDynamic(sizeof(ResetFrameInfo)),
                    GLBuffer::CreateDynamic(sizeof(std::uint32_t)));
    }

    void Fsr3::ClearHistory(const Resources& resources, int readIndex)
    {
        const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (const Texture& texture : resources.accumulation)
            glClearTexImage(texture.GetID(), 0, GL_RED, GL_FLOAT, zero);
        for (const Texture& texture : resources.luma)
            glClearTexImage(texture.GetID(), 0, GL_RED, GL_FLOAT, zero);
        glClearTexImage(resources.newLocks.GetID(), 0, GL_RED, GL_FLOAT, zero);
        glClearTexImage(resources.internalUpscaled[static_cast<std::size_t>(readIndex)].GetID(), 0, GL_RGBA, GL_FLOAT, zero);
        glClearTexImage(resources.lumaHistory[static_cast<std::size_t>(readIndex)].GetID(), 0, GL_RGBA, GL_FLOAT, zero);
        Upload(m_frameInfo, ResetFrameInfo);
    }

    void Fsr3::Dispatch(SceneFramebuffer& scene, const GLTexture& depth, const GLTexture& motion, const Frame& frame)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("FSR 3");

        // --- The resources at these sizes ---
        if (!m_resources.has_value() || m_resources->renderWidth != frame.renderWidth ||
            m_resources->renderHeight != frame.renderHeight || m_resources->displayWidth != frame.displayWidth ||
            m_resources->displayHeight != frame.displayHeight)
        {
            const int w = frame.renderWidth;
            const int h = frame.renderHeight;
            const int dw = frame.displayWidth;
            const int dh = frame.displayHeight;
            // Every level of the half size, down to 1 x 1: the pyramids sample any of them.
            const int spdLevelCount = static_cast<int>(std::floor(std::log2(std::max({w / 2, h / 2, 1})))) + 1;
            m_resources.reset();
            m_resources.emplace(Resources{
                .renderWidth = w, .renderHeight = h, .displayWidth = dw, .displayHeight = dh,
                .accumulation = {Texture(GL_R8, w, h), Texture(GL_R8, w, h)},
                .luma = {Texture(GL_R16F, w, h), Texture(GL_R16F, w, h)},
                .intermediate = Texture(GL_R16F, w, h),
                .shadingChange = Texture(GL_R8, w / 2, h / 2),
                .newLocks = Texture(GL_R8, dw, dh),
                .internalUpscaled = {Texture(GL_RGBA16F, dw, dh), Texture(GL_RGBA16F, dw, dh)},
                .spdMips = Texture(GL_RG16F, w / 2, h / 2, spdLevelCount),
                .farthestDepthMip1 = Texture(GL_R16F, w / 2, h / 2),
                .lumaHistory = {Texture(GL_RGBA8, w, h), Texture(GL_RGBA8, w, h)},
                .dilatedReactiveMasks = Texture(GL_RGBA8, w, h),
                .dilatedDepth = Texture(GL_R32F, w, h),
                .dilatedMotionVectors = Texture(GL_RG16F, w, h),
                .reconstructedPreviousNearestDepth = Texture(GL_R32UI, w, h),
                .output = GLTexture::CreateColorImage(dw, dh)});
            m_isReset = true;
        }
        const Resources& r = *m_resources;

        // --- This frame's halves of the pairs (AMD: odd frames read the second, write the first) ---
        const bool isOddFrame = (m_resourceFrameIndex & 1u) != 0;
        const std::size_t readIndex = isOddFrame ? 1 : 0;
        const std::size_t writeIndex = 1 - readIndex;
        const Texture& accumulationRead = r.accumulation[readIndex];
        const Texture& accumulationWrite = r.accumulation[writeIndex];
        const Texture& upscaledRead = r.internalUpscaled[readIndex];
        const Texture& upscaledWrite = r.internalUpscaled[writeIndex];
        const Texture& lumaHistoryRead = r.lumaHistory[readIndex];
        const Texture& lumaHistoryWrite = r.lumaHistory[writeIndex];
        const Texture& currentLuma = r.luma[readIndex];
        const Texture& previousLuma = r.luma[writeIndex];

        const bool reset = m_isReset;
        m_isReset = false;
        if (reset)
            ClearHistory(r, static_cast<int>(readIndex));

        // --- The constants (fsr3upscalerDispatch) ---
        Constants constants{};
        const glm::vec2 previousJitter = reset ? frame.jitter : m_previousJitter;
        constants.renderSize[0] = frame.renderWidth;
        constants.renderSize[1] = frame.renderHeight;
        constants.previousFrameRenderSize[0] = reset ? frame.renderWidth : m_previousRenderWidth;
        constants.previousFrameRenderSize[1] = reset ? frame.renderHeight : m_previousRenderHeight;
        constants.upscaleSize[0] = frame.displayWidth;
        constants.upscaleSize[1] = frame.displayHeight;
        constants.previousFrameUpscaleSize[0] = reset ? frame.displayWidth : m_previousDisplayWidth;
        constants.previousFrameUpscaleSize[1] = reset ? frame.displayHeight : m_previousDisplayHeight;
        constants.maxRenderSize[0] = frame.renderWidth;
        constants.maxRenderSize[1] = frame.renderHeight;
        constants.maxUpscaleSize[0] = frame.displayWidth;
        constants.maxUpscaleSize[1] = frame.displayHeight;

        const float aspectRatio = static_cast<float>(frame.renderWidth) / static_cast<float>(frame.renderHeight);
        const glm::vec4 deviceToViewDepth =
            CalculateDeviceToViewDepth(frame.nearPlane, frame.farPlane, frame.verticalFOV, aspectRatio);
        for (int index = 0; index < 4; ++index)
            constants.deviceToViewDepth[index] = deviceToViewDepth[index];

        constants.jitterOffset[0] = frame.jitter.x;
        constants.jitterOffset[1] = frame.jitter.y;
        constants.previousFrameJitterOffset[0] = previousJitter.x;
        constants.previousFrameJitterOffset[1] = previousJitter.y;

        // The motion is given in 0..1 of the picture already: AMD's motionVectorScale is the size in pixels it would
        // multiply pixels by, divided by that size again: 1.
        constants.motionVectorScale[0] = 1.0f;
        constants.motionVectorScale[1] = 1.0f;
        constants.downscaleFactor[0] = static_cast<float>(frame.renderWidth) / static_cast<float>(frame.displayWidth);
        constants.downscaleFactor[1] = static_cast<float>(frame.renderHeight) / static_cast<float>(frame.displayHeight);
        // The motion holds no jitter, so nothing to cancel.
        constants.motionVectorJitterCancellation[0] = 0.0f;
        constants.motionVectorJitterCancellation[1] = 0.0f;

        // The horizontal field of view from the vertical one.
        const float horizontalFOV = 2.0f * std::atan(std::tan(0.5f * frame.verticalFOV) * aspectRatio);
        constants.tanHalfFOV = std::tan(0.5f * horizontalFOV);

        // The phases of the jitter move towards the new count one at a time (a change of the render scale).
        const auto phaseCount = static_cast<float>(CalculateJitterPhaseCount(frame.renderWidth, frame.displayWidth));
        if (reset || m_jitterPhaseCount == 0.0f)
            m_jitterPhaseCount = phaseCount;
        else if (phaseCount > m_jitterPhaseCount)
            m_jitterPhaseCount += 1.0f;
        else if (phaseCount < m_jitterPhaseCount)
            m_jitterPhaseCount -= 1.0f;
        constants.jitterPhaseCount = m_jitterPhaseCount;

        constants.deltaTime = std::clamp(frame.deltaTime, 0.0f, 1.0f);
        // The scene is given before the exposure (no pre-exposure): nothing changes between frames.
        constants.deltaPreExposure = 1.0f;
        // One unit of the game is one metre.
        constants.viewSpaceToMetersFactor = 1.0f;
        m_frameIndex = reset ? 0.0f : m_frameIndex + 1.0f;
        constants.frameIndex = m_frameIndex;
        // AMD's defaults (fsr3upscalerCreate).
        constants.velocityFactor = 1.0f;
        constants.reactivenessScale = 1.0f;
        constants.shadingChangeScale = 1.0f;
        constants.accumulationAddedPerFrame = 1.0f / 3.0f;
        constants.minDisocclusionAccumulation = -1.0f / 3.0f;
        Upload(m_constants, constants);

        m_previousJitter = frame.jitter;
        m_previousRenderWidth = frame.renderWidth;
        m_previousRenderHeight = frame.renderHeight;
        m_previousDisplayWidth = frame.displayWidth;
        m_previousDisplayHeight = frame.displayHeight;

        // The single pass downsampler over the render size (ffxSpdSetup): tiles of 64 x 64 and the levels below it.
        const int spdGroupsX = CountGroups(frame.renderWidth, SpdTileSize);
        const int spdGroupsY = CountGroups(frame.renderHeight, SpdTileSize);
        const int largestSide = std::max(frame.renderWidth, frame.renderHeight);
        SpdConstants spd{};
        spd.mips = static_cast<std::uint32_t>(std::min(std::floor(std::log2(static_cast<float>(largestSide))), 12.0f));
        spd.numWorkGroups = static_cast<std::uint32_t>(spdGroupsX * spdGroupsY);
        spd.renderSize[0] = static_cast<std::uint32_t>(frame.renderWidth);
        spd.renderSize[1] = static_cast<std::uint32_t>(frame.renderHeight);
        Upload(m_spdConstants, spd);

        // RCAS: sharpness 0..1 as stops of AMD (0 the most), 2^-stops as a float and as two halves.
        RcasConstants rcas{};
        const float stops = -2.0f * frame.sharpness + 2.0f;
        const float linearSharpness = std::exp2(-stops);
        rcas.rcasConfig[0] = std::bit_cast<std::uint32_t>(linearSharpness);
        rcas.rcasConfig[1] = PackHalf(linearSharpness) | (PackHalf(linearSharpness) << 16);
        Upload(m_rcasConstants, rcas);

        // The timers of the passes, in the order the passes run (see SetPassTiming). A pass that does not run this frame
        // (RCAS without sharpening) leaves its timer alone.
        if (m_isPassTimingEnabled && m_passTimers.empty())
            m_passTimers.resize(PassNames.size());
        auto beginTiming = [this](std::size_t pass)
        {
            if (m_isPassTimingEnabled)
                m_passTimers[pass].Begin();
        };
        auto endTiming = [this](std::size_t pass)
        {
            if (m_isPassTimingEnabled)
                m_passTimers[pass].End();
        };

        beginTiming(0);
        // --- Clears of every frame ---
        // The depth rebuilt for the last frame is kept as the smallest of what lands on a pixel (imageAtomicMin on the
        // bits of the float, which sort as the floats do when positive): it starts at the far plane, 1.0.
        const std::uint32_t farDepthBits = std::bit_cast<std::uint32_t>(1.0f);
        glClearTexImage(r.reconstructedPreviousNearestDepth.GetID(), 0, GL_RED_INTEGER, GL_UNSIGNED_INT, &farDepthBits);
        const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (int level = 0; level < r.spdMips.GetLevelCount(); ++level)
            glClearTexImage(r.spdMips.GetID(), level, GL_RG, GL_FLOAT, zero);
        m_spdCounter.Clear();
        endTiming(0);
        std::size_t timedPass = 1;

        // --- Bindings shared by the passes ---
        for (GLuint unit = 0; unit < TextureUnitCount; ++unit)
            glBindSampler(unit, m_sampler.GetID());
        glBindBufferBase(GL_UNIFORM_BUFFER, ConstantsBinding, m_constants.GetID());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SpdCounterBinding, m_spdCounter.GetID());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, FrameInfoBinding, m_frameInfo.GetID());

        auto bindImage = [](GLuint unit, const Texture& texture, int level = 0)
        {
            glBindImageTexture(unit, texture.GetID(), std::min(level, texture.GetLevelCount() - 1), GL_FALSE, 0,
                               GL_READ_WRITE, texture.GetFormat());
        };
        auto bindTexture = [](GLuint unit, const Texture& texture) { glBindTextureUnit(unit, texture.GetID()); };
        const int sourceGroupsX = CountGroups(frame.renderWidth, TileSize);
        const int sourceGroupsY = CountGroups(frame.renderHeight, TileSize);
        const int displayGroupsX = CountGroups(frame.displayWidth, TileSize);
        const int displayGroupsY = CountGroups(frame.displayHeight, TileSize);
        auto dispatch = [&](const GLShaderProgram& program, int groupsX, int groupsY)
        {
            program.Use();
            beginTiming(timedPass);
            glDispatchCompute(static_cast<GLuint>(groupsX), static_cast<GLuint>(groupsY), 1);
            WaitForPass();
            endTiming(timedPass);
            ++timedPass;
        };

        // 1. Prepare inputs: the depth and motion grown over edges, the depth of the last frame rebuilt, the luma.
        motion.Bind(0);
        depth.Bind(1);
        scene.BindColorTexture(2);
        bindImage(0, r.dilatedMotionVectors);
        bindImage(1, r.dilatedDepth);
        bindImage(2, r.reconstructedPreviousNearestDepth);
        bindImage(3, r.intermediate);
        bindImage(4, currentLuma);
        dispatch(m_programs.prepareInputs, sourceGroupsX, sourceGroupsY);

        // 2. The luma pyramid: the exposure (frame info) and the farthest depth at half size.
        glBindBufferBase(GL_UNIFORM_BUFFER, SecondConstantsBinding, m_spdConstants.GetID());
        bindTexture(0, currentLuma);
        bindTexture(1, r.intermediate);
        for (int level = 0; level < 6; ++level)
            bindImage(static_cast<GLuint>(level), r.spdMips, level);
        bindImage(6, r.farthestDepthMip1);
        dispatch(m_programs.lumaPyramid, spdGroupsX, spdGroupsY);

        // 3. The pyramid of the change of shading (the same levels again; SPD reset its counter at the end).
        bindTexture(0, currentLuma);
        bindTexture(1, previousLuma);
        bindTexture(2, r.dilatedMotionVectors);
        bindTexture(3, m_defaultExposure);
        for (int level = 0; level < 6; ++level)
            bindImage(static_cast<GLuint>(level), r.spdMips, level);
        dispatch(m_programs.shadingChangePyramid, spdGroupsX, spdGroupsY);

        // 4. The change of shading at half size.
        bindTexture(0, r.spdMips);
        bindImage(0, r.shadingChange);
        dispatch(m_programs.shadingChange, CountGroups(frame.renderWidth / 2, TileSize),
                 CountGroups(frame.renderHeight / 2, TileSize));

        // 5. Reactivity: where the history counts less, the new locks, this frame's accumulation. The rebuilt depth is an
        // integer texture: no linear sampler on its unit (it would make it incomplete).
        bindTexture(0, r.reconstructedPreviousNearestDepth);
        glBindSampler(0, 0);
        bindTexture(1, r.dilatedMotionVectors);
        bindTexture(2, r.dilatedDepth);
        bindTexture(3, m_hasReactiveMask ? *m_reactive : m_defaultReactivity);
        bindTexture(4, m_defaultReactivity);
        bindTexture(5, accumulationRead);
        bindTexture(6, r.shadingChange);
        bindTexture(7, currentLuma);
        bindTexture(8, m_defaultExposure);
        bindImage(0, r.dilatedReactiveMasks);
        bindImage(1, r.newLocks);
        bindImage(2, accumulationWrite);
        dispatch(m_programs.prepareReactivity, sourceGroupsX, sourceGroupsY);
        glBindSampler(0, m_sampler.GetID());

        // 6. Luma instability, from the history of the luma.
        bindTexture(0, m_defaultExposure);
        bindTexture(1, r.dilatedReactiveMasks);
        bindTexture(2, r.dilatedMotionVectors);
        bindTexture(4, lumaHistoryRead);
        bindTexture(5, r.farthestDepthMip1);
        bindTexture(6, currentLuma);
        bindImage(0, lumaHistoryWrite);
        bindImage(1, r.intermediate);
        dispatch(m_programs.lumaInstability, sourceGroupsX, sourceGroupsY);

        // 7. Accumulate: the picture at the display size. With sharpening only the history is written, and RCAS writes the
        // result from it.
        bindTexture(0, m_defaultExposure);
        bindTexture(1, r.dilatedReactiveMasks);
        bindTexture(2, r.dilatedMotionVectors);
        bindTexture(3, upscaledRead);
        bindTexture(4, m_lanczosTable);
        bindTexture(5, r.farthestDepthMip1);
        bindTexture(6, currentLuma);
        bindTexture(7, r.intermediate);
        scene.BindColorTexture(8);
        bindImage(0, upscaledWrite);
        r.output->BindAsReadWriteImage(1);
        bindImage(2, r.newLocks);
        dispatch(frame.isSharpened ? m_programs.accumulateSharpened : m_programs.accumulate, displayGroupsX, displayGroupsY);

        // 8. RCAS.
        if (frame.isSharpened)
        {
            glBindBufferBase(GL_UNIFORM_BUFFER, SecondConstantsBinding, m_rcasConstants.GetID());
            bindTexture(0, m_defaultExposure);
            bindTexture(1, upscaledWrite);
            r.output->BindAsReadWriteImage(0);
            dispatch(m_programs.rcas, CountGroups(frame.displayWidth, RcasTileSize),
                     CountGroups(frame.displayHeight, RcasTileSize));
        }

        // The sampler of FSR off the units again: the passes after expect the filtering of their own textures.
        for (GLuint unit = 0; unit < TextureUnitCount; ++unit)
            glBindSampler(unit, 0);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT);

        scene.SwapUpscaledColor(*m_resources->output);

        // Everything the timers have finished. The GPU works a few frames behind (more in a slow frame of 60 ms), so a
        // timer may have several frames ready, or none.
        for (std::size_t pass = 0; pass < m_passTimers.size(); ++pass)
            while (const std::optional<float> milliseconds = m_passTimers[pass].Collect())
                m_passTimes.push_back(PassTime{PassNames[pass], *milliseconds});
        m_hasReactiveMask = false;
        m_resourceFrameIndex = (m_resourceFrameIndex + 1) % 16;
    }

    void Fsr3::CaptureOpaque(const SceneFramebuffer& scene)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("FSR 3 opaque scene");

        const int width = scene.GetWidth();
        const int height = scene.GetHeight();
        if (!m_opaque.has_value() || m_opaqueWidth != width || m_opaqueHeight != height)
        {
            m_opaque = Texture(GL_RGBA16F, width, height);
            m_reactive = Texture(GL_R8, width, height);
            m_opaqueWidth = width;
            m_opaqueHeight = height;
        }
        scene.CopyColorTo(m_opaque->GetID());
    }

    void Fsr3::GenerateReactiveMask(const SceneFramebuffer& scene)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("FSR 3 reactive mask");

        if (!m_opaque.has_value() || scene.GetWidth() != m_opaqueWidth || scene.GetHeight() != m_opaqueHeight)
            return;
        m_programs.generateReactive.Use();
        glBindTextureUnit(0, m_opaque->GetID());
        scene.BindColorTexture(1);
        glBindImageTexture(0, m_reactive->GetID(), 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R8);
        glDispatchCompute(static_cast<GLuint>(CountGroups(m_opaqueWidth, 8)),
                          static_cast<GLuint>(CountGroups(m_opaqueHeight, 8)), 1);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);
        m_hasReactiveMask = true;
    }

    void Fsr3::Reset() noexcept
    {
        m_isReset = true;
    }

    Fsr3::Fsr3(Programs programs, Texture lanczosTable, Texture defaultReactivity, Texture defaultExposure, Sampler sampler,
               GLBuffer constants, GLBuffer spdConstants, GLBuffer rcasConstants, GLBuffer frameInfo, GLBuffer spdCounter)
        : m_programs(std::move(programs)), m_lanczosTable(std::move(lanczosTable)),
          m_defaultReactivity(std::move(defaultReactivity)), m_defaultExposure(std::move(defaultExposure)),
          m_sampler(std::move(sampler)), m_constants(std::move(constants)), m_spdConstants(std::move(spdConstants)),
          m_rcasConstants(std::move(rcasConstants)), m_frameInfo(std::move(frameInfo)), m_spdCounter(std::move(spdCounter))
    {}
}
