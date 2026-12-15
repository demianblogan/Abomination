#include "Renderer/FogVolume.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>
#include <glm/matrix.hpp>

#include <cmath>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The size of a work group of the compute shader (local_size_x and local_size_y of FogVolume.comp).
        constexpr int WorkGroupSize = 8;
    }

    std::expected<FogVolume, std::string> FogVolume::Create(const std::filesystem::path& computeShaderPath)
    {
        std::expected<GLShaderProgram, std::string> program = GLShaderProgram::CreateComputeFromFile(computeShaderPath);
        if (!program.has_value())
            return std::unexpected(program.error());

        // Only the storage: the compute shader writes every cell before anything reads it.
        GLTexture texture = GLTexture::CreateVolume({}, Width, Height, Depth, 4);
        GLTexture firstHistory = GLTexture::CreateVolume({}, Width, Height, Depth, 4);
        GLTexture secondHistory = GLTexture::CreateVolume({}, Width, Height, Depth, 4);
        return FogVolume(std::move(*program), std::move(texture), std::move(firstHistory), std::move(secondHistory));
    }

    void FogVolume::Update(const View& view, const LightProbeVolume& probes, const Fog& fog, const glm::vec3& towardsSun,
                           const LevelSunShadow* levelSunShadow, float forwardScattering, float shaftStrength,
                           bool pixelShafts)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Fog volume");

        m_program.Use();
        probes.fog.Bind(ProbeFogTextureUnit);
        probes.sun.Bind(ProbeSunTextureUnit);
        m_texture.BindAsImage(FogVolumeImageUnit);
        SetProbeGridUniforms(m_program, probes,
                             {.corner = FogVolumeProbeCornerUniform, .scale = FogVolumeProbeScaleUniform,
                              .coarseCorner = FogVolumeProbeCoarseCornerUniform,
                              .coarseScale = FogVolumeProbeCoarseScaleUniform, .fineSize = FogVolumeProbeFineSizeUniform,
                              .coarseSize = FogVolumeProbeCoarseSizeUniform});
        m_program.SetUniform(FogVolumeInverseProjectionUniform, glm::inverse(view.projectionMatrix));
        m_program.SetUniform(FogVolumeViewToWorldUniform, glm::inverse(view.viewMatrix));
        m_program.SetUniform(FogVolumeDensityUniform, fog.density);
        m_program.SetUniform(FogVolumeHeightFalloffUniform, fog.heightFalloff);
        m_program.SetUniform(FogVolumeBaseHeightUniform, fog.baseHeight);
        m_program.SetUniform(FogVolumeNearDepthUniform, NearDepth);
        m_program.SetUniform(FogVolumeFarDepthUniform, FarDepth);

        // The sun in the fog. Without the shadow of the level the shader reads only the probes, and the samplers of the
        // shadow stay unbound: a shader may declare a sampler it never reads.
        const bool hasLevelSunShadow = levelSunShadow != nullptr && levelSunShadow->IsDrawn();
        if (hasLevelSunShadow)
        {
            levelSunShadow->Bind(LevelSunDepthTextureUnit, LevelGlassColorTextureUnit, LevelGlassDepthTextureUnit);
            m_program.SetUniform(FogVolumeWorldToLevelSunUniform, levelSunShadow->GetWorldToTexture());
        }
        m_program.SetUniform(FogVolumeHasLevelSunShadowUniform, hasLevelSunShadow);
        m_program.SetUniform(FogVolumeTowardsSunUniform, towardsSun);
        m_program.SetUniform(FogVolumeSunLightUniform, probes.fogSunLight);
        m_program.SetUniform(FogVolumeForwardScatteringUniform, forwardScattering);
        m_program.SetUniform(FogVolumeShaftStrengthUniform, shaftStrength);
        m_program.SetUniform(FogVolumePixelShaftsUniform, pixelShafts && hasLevelSunShadow);

        // The light of the frames before (see HistoryWeight): this frame writes one history and reads the other.
        const GLTexture& written = m_histories[m_frameIndex % 2];
        const GLTexture& read = m_histories[(m_frameIndex + 1) % 2];
        written.BindAsImage(FogVolumeHistoryImageUnit);
        read.Bind(FogVolumeHistoryTextureUnit);
        m_program.SetUniform(FogVolumePreviousWorldToScreenUniform, m_previousWorldToScreen);
        m_program.SetUniform(FogVolumeHistoryWeightUniform, m_hasHistory ? HistoryWeight : 0.0f);

        // How far the points are moved this frame. Across the cell: the Halton sequence of bases 2 and 3 (0.5, 0.25,
        // 0.75, ... and 0.33, 0.67, 0.11, ...), points that fill a square evenly in whatever number of frames, here 8
        // of them, a quarter of a cell around its middle (the 4 points already cover the cell, see PointsInCell).
        // Along the slice: the fractions of the frame number times the golden ratio (0.62, 0.24, 0.85, ...), which
        // also never bunch up.
        constexpr auto Halton = [](std::uint32_t index, std::uint32_t base) {
            float result = 0.0f;
            float fraction = 1.0f;
            for (; index > 0; index /= base)
            {
                fraction /= static_cast<float>(base);
                result += fraction * static_cast<float>(index % base);
            }
            return result;
        };
        const std::uint32_t haltonIndex = m_frameIndex % 8 + 1;
        const float alongSlice = std::fmod(static_cast<float>(m_frameIndex % 1024) * 0.618034f, 1.0f);
        m_program.SetUniform(FogVolumeJitterUniform,
                             glm::vec3((Halton(haltonIndex, 2) - 0.5f) * 0.5f, (Halton(haltonIndex, 3) - 0.5f) * 0.5f,
                                       alongSlice));

        // One invocation per column, in groups of 8 x 8 (rounded up: the shader skips the columns past the edge).
        glDispatchCompute((Width + WorkGroupSize - 1) / WorkGroupSize, (Height + WorkGroupSize - 1) / WorkGroupSize, 1);

        // The shaders that read the box later must see what was written: without the barrier they might read the cells
        // before the compute shader has finished writing them.
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);

        m_previousWorldToScreen = view.projectionMatrix * view.viewMatrix;
        m_hasHistory = true;
        ++m_frameIndex;
    }

    const GLTexture& FogVolume::GetTexture() const noexcept
    {
        return m_texture;
    }

    FogVolume::FogVolume(GLShaderProgram program, GLTexture texture, GLTexture firstHistory,
                         GLTexture secondHistory) noexcept
        : m_program(std::move(program))
        , m_texture(std::move(texture))
        , m_histories{std::move(firstHistory), std::move(secondHistory)}
    {}
}
