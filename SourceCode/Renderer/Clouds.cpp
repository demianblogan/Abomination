#include "Renderer/Clouds.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/CloudNoise.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>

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

        static_assert((Clouds::MapWidth / 4) % (Clouds::BlockSize * WorkGroupSize) == 0 &&
                          Clouds::MapHeight % (Clouds::BlockSize * WorkGroupSize) == 0,
                      "the work groups must cover the map exactly");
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
        return Clouds(std::move(*program), GLTexture::CreatePanorama(MapWidth, MapHeight), std::move(noise));
    }

    namespace
    {
        // The longest time one update moves the clouds by, in seconds (see Update).
        constexpr float MaximumElapsed = 0.25f;
    }

    void Clouds::Update(float time, const CloudSettings& settings, const Sun& sun, const glm::vec3& horizonColor,
                        const glm::vec3& topColor, int parts)
    {
        PROFILE_ZONE();

        // The time since the last frame; none when the time went back (a new level starts it again). No more than a
        // quarter of a second: after the clouds stood still (see Renderer::StillScene) they go on from where they
        // stopped, not with a jump across the time they stood.
        const float elapsed = std::clamp(time - m_lastTime, 0.0f, MaximumElapsed);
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
        m_program.SetUniform(CloudsTowardsSunUniform, sun.towardsSun);
        m_program.SetUniform(CloudsSunLightUniform, sun.color * sun.intensity);
        m_program.SetUniform(CloudsHorizonColorUniform, horizonColor);
        m_program.SetUniform(CloudsTopColorUniform, topColor);
        m_program.SetUniform(CloudsViewStepScaleUniform, std::clamp(settings.viewStepScale, 0.25f, 1.0f));
        m_program.SetUniform(CloudsSunStepsUniform, std::clamp(settings.sunSteps, 1, 6));

        // Where along its first step every walk begins: the fractions of the frame number times the golden ratio (0.62,
        // 0.24, 0.85, ...), which never bunch up, so the walks of a texel over the frames fill its first step evenly.
        m_program.SetUniform(CloudsJitterUniform, std::fmod(static_cast<float>(m_frameIndex % 1024) * 0.618034f, 1.0f));

        // The first time the whole map, nothing old kept (a block of one texel). Then one texel of every block of one
        // part of the map (a band of columns), the parts by turns: the same texel of the block for all of them.
        parts = (parts == 4) ? 4 : 2;
        const int blockSize = m_isReady ? BlockSize : 1;
        const int columnCount = m_isReady ? MapWidth / parts : MapWidth;
        const auto part = static_cast<int>(m_frameIndex % static_cast<std::uint32_t>(parts));
        m_program.SetUniform(CloudsBlockSizeUniform, blockSize);
        const std::size_t round = m_frameIndex / static_cast<std::uint32_t>(parts);
        m_program.SetUniform(CloudsBlockTexelUniform, m_isReady ? BlockOrder[round % BlockOrder.size()] : 0);
        m_program.SetUniform(CloudsFirstColumnUniform, m_isReady ? part * columnCount : 0);
        m_program.SetUniform(CloudsHistoryWeightUniform, m_isReady ? HistoryWeight : 0.0f);
        glDispatchCompute(columnCount / blockSize / WorkGroupSize, MapHeight / blockSize / WorkGroupSize, 1);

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

    Clouds::Clouds(GLShaderProgram program, GLTexture map, std::future<Noise> noise) noexcept
        : m_program(std::move(program))
        , m_map(std::move(map))
        , m_noise(std::move(noise))
    {}
}
