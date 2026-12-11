#include "Renderer/Clouds.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/CloudNoise.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>
#include <glm/common.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The size of a work group of the compute shader (local_size_x and local_size_y of Clouds.comp).
        constexpr int WorkGroupSize = 8;

        // The order the texels of a block are computed in, frame after frame (x + y * BlockSize): the Bayer matrix, in
        // which every next texel lies as far as possible from the ones before. In 4 frames every 2 x 2 corner of the
        // block has had one, so a change of the clouds shows evenly over the whole map, not in stripes.
        constexpr std::array<int, Clouds::BlockSize * Clouds::BlockSize> BlockOrder = {
            0, 10, 2, 8, 5, 15, 7, 13, 1, 11, 3, 9, 4, 14, 6, 12,
        };

        static_assert(Clouds::MapWidth % (Clouds::BlockSize * WorkGroupSize) == 0 &&
                          Clouds::MapHeight % (Clouds::BlockSize * WorkGroupSize) == 0,
                      "the work groups must cover the map exactly");
        static_assert(Clouds::ShadowMapSize % (Clouds::ShadowBlockSize * WorkGroupSize) == 0,
                      "the work groups must cover the shadow exactly");
    }

    std::expected<Clouds, std::string> Clouds::Create(const std::filesystem::path& computeShaderPath)
    {
        std::expected<GLShaderProgram, std::string> program = GLShaderProgram::CreateComputeFromFile(computeShaderPath);
        if (!program.has_value())
            return std::unexpected(program.error());

        // std::launch::async: on another thread at once, not when the result is first asked for. The noise functions
        // spread their work over all the cores themselves.
        std::future<Noise> noise = std::async(std::launch::async, [] {
            return Noise{.shape = GenerateCloudShapeNoise(CloudShapeTextureSize),
                         .detail = GenerateCloudDetailNoise(CloudDetailTextureSize),
                         .weather = GenerateCloudWeather(CloudWeatherTextureSize)};
        });
        return Clouds(std::move(*program), GLTexture::CreatePanorama(MapWidth, MapHeight),
                      GLTexture::CreateFloatImage(ShadowMapSize, ShadowMapSize), std::move(noise));
    }

    void Clouds::Update(float time, const CloudSettings& settings, const glm::vec3& eyes, const Sun& sun,
                        const glm::vec3& horizonColor, const glm::vec3& topColor)
    {
        PROFILE_ZONE();

        // The time since the last frame; none when the time went back (a new level starts it again).
        const float elapsed = std::max(time - m_lastTime, 0.0f);
        m_lastTime = time;
        m_windOffset += WindDirection * settings.windSpeed * elapsed;
        m_detailOffset += DetailDrift * settings.windSpeed * elapsed;

        // The noise, once the thread has made it: wait_for(0) only asks whether it is ready, without waiting.
        if (!m_shapeTexture.has_value())
        {
            if (!m_noise.valid() || m_noise.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            const Noise noise = m_noise.get();
            m_shapeTexture = GLTexture::CreateVolume(noise.shape, CloudShapeTextureSize, CloudShapeTextureSize,
                                                     CloudShapeTextureSize, 4, true);
            m_detailTexture = GLTexture::CreateVolume(noise.detail, CloudDetailTextureSize, CloudDetailTextureSize,
                                                      CloudDetailTextureSize, 4, true);
            m_weatherTexture = GLTexture::CreateVolume(noise.weather, CloudWeatherTextureSize, CloudWeatherTextureSize, 1,
                                                       1, true);
        }

        PROFILE_GPU_ZONE("Clouds");

        m_program.Use();
        m_map.BindAsReadWriteImage(CloudMapImageUnit);
        m_shapeTexture->Bind(CloudShapeTextureUnit);
        m_detailTexture->Bind(CloudDetailTextureUnit);
        m_weatherTexture->Bind(CloudWeatherTextureUnit);
        m_program.SetUniform(CloudsWindOffsetUniform, m_windOffset);
        m_program.SetUniform(CloudsDetailOffsetUniform, m_detailOffset);
        m_program.SetUniform(CloudsCoverageUniform, settings.coverage);
        m_program.SetUniform(CloudsDensityUniform, settings.density);
        m_program.SetUniform(CloudsBottomUniform, settings.bottomHeight);
        m_program.SetUniform(CloudsTopUniform, settings.bottomHeight + settings.thickness);
        m_program.SetUniform(CloudsShadowStrengthUniform, settings.shadowStrength);
        m_program.SetUniform(CloudsEyesUniform, glm::vec3(eyes.x, 0.0f, eyes.z));
        m_program.SetUniform(CloudsTowardsSunUniform, sun.towardsSun);
        m_program.SetUniform(CloudsSunLightUniform, sun.color * sun.intensity);
        m_program.SetUniform(CloudsHorizonColorUniform, horizonColor);
        m_program.SetUniform(CloudsTopColorUniform, topColor);

        // Where along its first step every walk begins: the fractions of the frame number times the golden ratio (0.62,
        // 0.24, 0.85, ...), which never bunch up, so the walks of a texel over the frames fill its first step evenly.
        m_program.SetUniform(CloudsJitterUniform, std::fmod(static_cast<float>(m_frameIndex % 1024) * 0.618034f, 1.0f));

        // The first time the whole map, nothing old kept (a block of one texel); then one texel of every block.
        const bool wasReady = m_isReady;
        const int blockSize = m_isReady ? BlockSize : 1;
        m_program.SetUniform(CloudsBlockSizeUniform, blockSize);
        m_program.SetUniform(CloudsBlockTexelUniform, m_isReady ? BlockOrder[m_frameIndex % BlockOrder.size()] : 0);
        m_program.SetUniform(CloudsHistoryWeightUniform, m_isReady ? HistoryWeight : 0.0f);
        m_program.SetUniform(CloudsIsShadowUniform, false);
        glDispatchCompute(MapWidth / blockSize / WorkGroupSize, MapHeight / blockSize / WorkGroupSize, 1);

        // The shadow on the ground, the same program in its other mode, into the other image. The corner of the map moves
        // with the eyes a whole texel at a time: moved by less, the texels would fall on other points of the ground every
        // frame, and the edges of the shadows would crawl.
        const glm::vec2 eyesOnGround(eyes.x, eyes.z);
        constexpr float HalfSize = 0.5f * ShadowMapSize * ShadowTexelSize;
        m_shadowCorner = glm::floor((eyesOnGround - HalfSize) / ShadowTexelSize) * ShadowTexelSize;
        m_shadowMap.BindAsReadWriteImage(CloudMapImageUnit);
        m_program.SetUniform(CloudsIsShadowUniform, true);
        m_program.SetUniform(CloudsShadowCornerUniform, m_shadowCorner - eyesOnGround);
        m_program.SetUniform(CloudsShadowTexelSizeUniform, ShadowTexelSize);

        // The first time the whole map; then one texel of every 2 x 2 block, the diagonal first (0, 3, then 1, 2).
        constexpr std::array<int, ShadowBlockSize * ShadowBlockSize> ShadowBlockOrder = {0, 3, 1, 2};
        const int shadowBlockSize = wasReady ? ShadowBlockSize : 1;
        m_program.SetUniform(CloudsBlockSizeUniform, shadowBlockSize);
        m_program.SetUniform(CloudsBlockTexelUniform,
                             wasReady ? ShadowBlockOrder[m_frameIndex % ShadowBlockOrder.size()] : 0);
        glDispatchCompute(ShadowMapSize / shadowBlockSize / WorkGroupSize, ShadowMapSize / shadowBlockSize / WorkGroupSize,
                          1);

        // Sky.frag reads the map later in the frame: it must see what was written. And the next frame's shader reads the
        // old values back from the image.
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

        m_isReady = true;
        ++m_frameIndex;
    }

    bool Clouds::IsReady() const noexcept
    {
        return m_isReady;
    }

    const GLTexture& Clouds::GetMap() const noexcept
    {
        return m_map;
    }

    const GLTexture& Clouds::GetShadowMap() const noexcept
    {
        return m_shadowMap;
    }

    glm::vec2 Clouds::GetShadowCorner() const noexcept
    {
        return m_shadowCorner;
    }

    void BindCloudShadow(const GLShaderProgram& program, const Clouds* clouds, std::uint32_t hasUniform,
                         std::uint32_t cornerUniform, std::uint32_t inverseSizeUniform)
    {
        const bool hasShadow = clouds != nullptr && clouds->IsReady();
        program.SetUniform(hasUniform, hasShadow);
        if (!hasShadow)
            return;
        clouds->GetShadowMap().Bind(CloudShadowTextureUnit);
        program.SetUniform(cornerUniform, clouds->GetShadowCorner());
        program.SetUniform(inverseSizeUniform, 1.0f / (Clouds::ShadowMapSize * Clouds::ShadowTexelSize));
    }

    Clouds::Clouds(GLShaderProgram program, GLTexture map, GLTexture shadowMap, std::future<Noise> noise) noexcept
        : m_program(std::move(program))
        , m_map(std::move(map))
        , m_shadowMap(std::move(shadowMap))
        , m_noise(std::move(noise))
    {}
}
