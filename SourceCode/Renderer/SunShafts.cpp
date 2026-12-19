#include "Renderer/SunShafts.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/SceneFramebuffer.h"

#include <glad/gl.h>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The size of a work group of SunShafts.comp along x and y.
        constexpr int WorkGroupSize = 8;

        // The stages of SunShafts.comp (see uniStage there).
        constexpr int MarchStage = 0;
        constexpr int BlurAcrossStage = 1;
        constexpr int BlurDownStage = 2;
        constexpr int CompositeStage = 3;

        void Dispatch(const GLShaderProgram& program, int stage, int width, int height)
        {
            program.SetUniform(ShaftsStageUniform, stage);
            program.SetUniform(ShaftsTargetSizeUniform, glm::vec2(static_cast<float>(width), static_cast<float>(height)));
            glDispatchCompute((width + WorkGroupSize - 1) / WorkGroupSize, (height + WorkGroupSize - 1) / WorkGroupSize, 1);
            // The next stage reads what this one wrote (as a texture, or the scene as an image).
            glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        }
    }

    std::expected<SunShafts, std::string> SunShafts::Create(const std::filesystem::path& shaderPath)
    {
        std::expected<GLShaderProgram, std::string> program = GLShaderProgram::CreateComputeFromFile(shaderPath);
        if (!program.has_value())
            return std::unexpected(program.error());
        return SunShafts(std::move(*program));
    }

    void SunShafts::Apply(SceneFramebuffer& scene, const View& view, const Fog& fog, const LevelSunShadow& levelSunShadow,
                          const glm::vec3& towardsSun, const glm::vec3& fogSunLight, float forwardScattering,
                          float shaftStrength, int divisor, bool keepsBeams)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Sun shafts");

        const int width = scene.GetWidth();
        const int height = scene.GetHeight();
        divisor = std::max(divisor, 1);
        const int halfWidth = std::max((width + divisor - 1) / divisor, 1);
        const int halfHeight = std::max((height + divisor - 1) / divisor, 1);
        if (!m_shafts.has_value() || m_shafts->GetWidth() != halfWidth || m_shafts->GetHeight() != halfHeight)
        {
            m_shafts = GLTexture::CreateColorImage(halfWidth, halfHeight);
            m_blurred = GLTexture::CreateColorImage(halfWidth, halfHeight);
            keepsBeams = false;
        }

        m_program.Use();
        scene.BindDepthTexture(ShaftsDepthTextureUnit);
        levelSunShadow.Bind(ShaftsLevelSunDepthTextureUnit, ShaftsLevelGlassColorTextureUnit,
                            ShaftsLevelGlassDepthTextureUnit);
        m_program.SetUniform(ShaftsInverseProjectionUniform, glm::inverse(view.projectionMatrix));
        m_program.SetUniform(ShaftsViewToWorldUniform, glm::inverse(view.viewMatrix));
        m_program.SetUniform(ShaftsFogDensityUniform, fog.density);
        m_program.SetUniform(ShaftsFogHeightFalloffUniform, fog.heightFalloff);
        m_program.SetUniform(ShaftsFogBaseHeightUniform, fog.baseHeight);
        m_program.SetUniform(ShaftsFogColorUniform, fog.color);
        m_program.SetUniform(ShaftsWorldToLevelSunUniform, levelSunShadow.GetWorldToTexture());
        m_program.SetUniform(ShaftsTowardsSunUniform, towardsSun);
        m_program.SetUniform(ShaftsSunLightUniform, fogSunLight);
        m_program.SetUniform(ShaftsForwardScatteringUniform, forwardScattering);
        m_program.SetUniform(ShaftsStrengthUniform, shaftStrength);
        m_program.SetUniform(ShaftsReachUniform, Reach);

        // The walk into the smaller picture; blurred across into the second one, down back into the first.
        if (!keepsBeams)
        {
            m_shafts->BindAsReadWriteImage(ShaftsOutImageUnit);
            Dispatch(m_program, MarchStage, halfWidth, halfHeight);
            m_shafts->Bind(ShaftsInTextureUnit);
            m_blurred->BindAsReadWriteImage(ShaftsOutImageUnit);
            Dispatch(m_program, BlurAcrossStage, halfWidth, halfHeight);
            m_blurred->Bind(ShaftsInTextureUnit);
            m_shafts->BindAsReadWriteImage(ShaftsOutImageUnit);
            Dispatch(m_program, BlurDownStage, halfWidth, halfHeight);
        }

        // Onto the scene, at its every pixel.
        m_shafts->Bind(ShaftsInTextureUnit);
        scene.BindColorAsImage(ShaftsSceneImageUnit);
        Dispatch(m_program, CompositeStage, width, height);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT | GL_TEXTURE_UPDATE_BARRIER_BIT);
    }

    SunShafts::SunShafts(GLShaderProgram program) noexcept
        : m_program(std::move(program))
    {}
}
