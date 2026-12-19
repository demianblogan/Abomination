#include "Renderer/MotionBlur.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/SceneFramebuffer.h"

#include <glad/gl.h>
#include <glm/matrix.hpp>
#include <glm/vec4.hpp>

#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The size of a work group of MotionBlur.comp along x and y.
        constexpr int WorkGroupSize = 8;
    }

    glm::vec2 MotionBlur::CalculatePreviousCoordinates(const glm::mat4& currentToPrevious, const glm::vec2& coordinates,
                                                       float depth) noexcept
    {
        // 0..1 into the -1..1 of OpenGL, to the last frame, divided by w (the perspective), and back into 0..1.
        const glm::vec4 previous = currentToPrevious * glm::vec4(coordinates * 2.0f - 1.0f, depth * 2.0f - 1.0f, 1.0f);
        return glm::vec2(previous) / previous.w * 0.5f + 0.5f;
    }

    std::expected<MotionBlur, std::string> MotionBlur::Create(const std::filesystem::path& shaderPath)
    {
        std::expected<GLShaderProgram, std::string> program = GLShaderProgram::CreateComputeFromFile(shaderPath);
        if (!program.has_value())
            return std::unexpected(program.error());
        return MotionBlur(std::move(*program));
    }

    void MotionBlur::Apply(SceneFramebuffer& scene, const glm::mat4& viewProjection, const MotionBlurSettings& settings)
    {
        const bool hadPrevious = m_hasPrevious;
        const glm::mat4 previousViewProjection = m_previousViewProjection;
        m_previousViewProjection = viewProjection;
        m_hasPrevious = true;
        if (!settings.isEnabled || !hadPrevious)
            return;

        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Motion blur");

        const int width = scene.GetWidth();
        const int height = scene.GetHeight();
        if (!m_blurred.has_value() || m_blurred->GetWidth() != width || m_blurred->GetHeight() != height)
            m_blurred = GLTexture::CreateColorImage(width, height);

        m_program.Use();
        scene.BindColorTexture(MotionBlurSceneTextureUnit);
        scene.BindDepthTexture(MotionBlurDepthTextureUnit);
        m_blurred->BindAsReadWriteImage(MotionBlurTargetImageUnit);
        // In double, as TemporalAntiAliasing::CalculateCurrentToPrevious: in float a camera standing still moves far points.
        m_program.SetUniform(MotionBlurCurrentToPreviousUniform, 
                             glm::mat4(glm::dmat4(previousViewProjection) * glm::inverse(glm::dmat4(viewProjection))));
        m_program.SetUniform(MotionBlurStrengthUniform, settings.strength);
        m_program.SetUniform(MotionBlurMaxLengthUniform, settings.maxLengthInPixels);
        glDispatchCompute((width + WorkGroupSize - 1) / WorkGroupSize, (height + WorkGroupSize - 1) / WorkGroupSize, 1);

        // The copy back into the scene must see what the shader wrote, and so must what draws into the scene next.
        glMemoryBarrier(GL_TEXTURE_UPDATE_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT);
        scene.CopyColorFrom(*m_blurred);
    }

    MotionBlur::MotionBlur(GLShaderProgram program) noexcept
        : m_program(std::move(program))
    {}
}
