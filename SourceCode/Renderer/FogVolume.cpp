#include "Renderer/FogVolume.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>
#include <glm/matrix.hpp>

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
        return FogVolume(std::move(*program), std::move(texture));
    }

    void FogVolume::Update(const View& view, const LightProbeVolume& probes, const Fog& fog, const glm::vec3& towardsSun,
                           const LevelSunShadow* levelSunShadow, float forwardScattering, float shaftStrength) const
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Fog volume");

        m_program.Use();
        probes.fog.Bind(ProbeFogTextureUnit);
        probes.sun.Bind(ProbeSunTextureUnit);
        m_texture.BindAsImage(FogVolumeImageUnit);
        m_program.SetUniform(FogVolumeProbeCornerUniform, probes.corner);
        m_program.SetUniform(FogVolumeProbeScaleUniform, probes.scale);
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

        // One invocation per column, in groups of 8 x 8 (rounded up: the shader skips the columns past the edge).
        glDispatchCompute((Width + WorkGroupSize - 1) / WorkGroupSize, (Height + WorkGroupSize - 1) / WorkGroupSize, 1);

        // The shaders that read the box later must see what was written: without the barrier they might read the cells
        // before the compute shader has finished writing them.
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);
    }

    const GLTexture& FogVolume::GetTexture() const noexcept
    {
        return m_texture;
    }

    FogVolume::FogVolume(GLShaderProgram program, GLTexture texture) noexcept
        : m_program(std::move(program))
        , m_texture(std::move(texture))
    {}
}
