#include "Renderer/TemporalAntiAliasing.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/SceneFramebuffer.h"

#include <glad/gl.h>
#include <glm/matrix.hpp>

#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The size of a work group of TemporalAntiAliasing.comp along x and y.
        constexpr int WorkGroupSize = 8;

        // The steps of the shader (TemporalAntiAliasingStageUniform).
        constexpr int MotionStage = 0;
        constexpr int ResolveStage = 1;
        constexpr int WeaponMotionStage = 2;

        // The number at an index of the Halton sequence of a base, 0..1: the digits of the index in that base read
        // backwards after the point (index 1 in base 2 is 1 -> 0.1 = 0.5, 2 is 10 -> 0.01 = 0.25, 3 is 11 -> 0.11 = 0.75).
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

        void Dispatch(const GLShaderProgram& program, int stage, int width, int height)
        {
            program.SetUniform(TemporalAntiAliasingStageUniform, stage);
            glDispatchCompute(static_cast<GLuint>((width + WorkGroupSize - 1) / WorkGroupSize),
                              static_cast<GLuint>((height + WorkGroupSize - 1) / WorkGroupSize), 1);
            // What the shader wrote is read next as a texture (the motion by the resolve, the result by the passes after it)
            // and drawn into as the scene (the result, at the next frame).
            glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT);
        }
    }

    glm::mat4 TemporalAntiAliasing::CalculateCurrentToPrevious(const glm::mat4& previous, const glm::mat4& current) noexcept
    {
        // In double: the inverse of a projection in float is off by about 3e-5 in its numbers, and a far point (a depth
        // near 1) multiplies that into pixels. A camera standing still then moved every pixel a little every frame, the
        // history was read beside its place, and the picture blurred, darkened and shimmered. In double the error is
        // far below a pixel.
        return glm::mat4(glm::dmat4(previous) * glm::inverse(glm::dmat4(current)));
    }

    glm::vec2 TemporalAntiAliasing::CalculateJitter(std::uint32_t frameIndex) noexcept
    {
        // From index 1: index 0 is 0 in every base, a corner of the pixel twice in a row.
        const std::uint32_t index = frameIndex % JitterCount + 1;
        return {CalculateHalton(index, 2) - 0.5f, CalculateHalton(index, 3) - 0.5f};
    }

    glm::vec2 TemporalAntiAliasing::ToScreenShift(const glm::vec2& jitter, int width, int height) noexcept
    {
        return jitter * 2.0f / glm::vec2(static_cast<float>(width), static_cast<float>(height));
    }

    glm::mat4 TemporalAntiAliasing::JitterProjection(const glm::mat4& projection, const glm::vec2& screenShift) noexcept
    {
        // A point lands at x_clip / w on the screen (-1..1 across its width), and a perspective projection makes w the
        // distance in front of the eyes, -z of the view. The third column multiplies z: adding a to its x adds a * z to
        // x_clip, so -a to the place on the screen (z is negative in front), for every distance alike.
        glm::mat4 jittered = projection;
        jittered[2][0] -= screenShift.x;
        jittered[2][1] -= screenShift.y;
        return jittered;
    }

    std::expected<TemporalAntiAliasing, std::string> TemporalAntiAliasing::Create(const std::filesystem::path& shaderPath)
    {
        std::expected<GLShaderProgram, std::string> program = GLShaderProgram::CreateComputeFromFile(shaderPath);
        if (!program.has_value())
            return std::unexpected(program.error());
        return TemporalAntiAliasing(std::move(*program));
    }

    glm::vec2 TemporalAntiAliasing::GetJitter() const noexcept
    {
        return CalculateJitter(m_frameIndex);
    }

    void TemporalAntiAliasing::BeginFrame(SceneFramebuffer& scene, int width, int height)
    {
        // The scene shows the result of the last frame (see Resolve): it becomes the history, and the old history, which
        // nothing needs any more, is drawn into (Begin clears it). A scene of another size is made again by Begin, and
        // the history is forgotten (see CaptureMotion).
        if (!m_hasHistory || !m_history.has_value() || scene.GetWidth() != width || scene.GetHeight() != height ||
            m_history->GetWidth() != width || m_history->GetHeight() != height)
            return;
        scene.SwapColorTexture(*m_history);
    }

    void TemporalAntiAliasing::CaptureMotion(const SceneFramebuffer& scene, const glm::mat4& viewProjection)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("TAA motion");

        const int width = scene.GetWidth();
        const int height = scene.GetHeight();
        if (!m_motion.has_value() || m_motion->GetWidth() != width || m_motion->GetHeight() != height)
        {
            m_motion = GLTexture::CreateMotionImage(width, height);
            m_depth = GLTexture::CreateDepthImage(width, height);
            m_result = GLTexture::CreateColorImage(width, height);
            m_history = GLTexture::CreateColorImage(width, height);
            m_hasHistory = false;
        }

        // At the first frame there is no camera before: no motion.
        const glm::mat4 previous = m_hasPrevious ? m_previousViewProjection : viewProjection;
        m_previousViewProjection = viewProjection;
        m_hasPrevious = true;

        m_program.Use();
        scene.BindDepthTexture(TemporalAntiAliasingDepthTextureUnit);
        m_motion->BindAsMotionImage(TemporalAntiAliasingMotionImageUnit);
        m_depth->BindAsDepthImage(TemporalAntiAliasingDepthImageUnit);
        const GLTexture* objectMotion = scene.GetObjectMotion();
        if (objectMotion != nullptr)
            objectMotion->Bind(TemporalAntiAliasingObjectMotionTextureUnit);
        m_program.SetUniform(TemporalAntiAliasingHasObjectMotionUniform, objectMotion != nullptr);
        m_program.SetUniform(TemporalAntiAliasingCurrentToPreviousUniform, 
                             CalculateCurrentToPrevious(previous, viewProjection));
        Dispatch(m_program, MotionStage, width, height);
    }

    void TemporalAntiAliasing::CaptureWeaponMotion(const SceneFramebuffer& scene, const glm::mat4& weaponProjection,
                                                   const glm::mat4& worldProjection)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("TAA weapon motion");

        const GLTexture* objectMotion = scene.GetObjectMotion();
        const int width = scene.GetWidth();
        const int height = scene.GetHeight();
        if (objectMotion == nullptr || !m_motion.has_value() || m_motion->GetWidth() != width ||
            m_motion->GetHeight() != height)
            return;

        m_program.Use();
        scene.BindDepthTexture(TemporalAntiAliasingDepthTextureUnit);
        objectMotion->Bind(TemporalAntiAliasingObjectMotionTextureUnit);
        m_motion->BindAsMotionImage(TemporalAntiAliasingMotionImageUnit);
        m_depth->BindAsDepthImage(TemporalAntiAliasingDepthImageUnit);
        // The jitter of a projection is in [2][0] and [2][1]: these two stay.
        m_program.SetUniform(TemporalAntiAliasingWeaponDepthFactorsUniform,
                             glm::vec2(weaponProjection[2][2], weaponProjection[3][2]));
        m_program.SetUniform(TemporalAntiAliasingWorldDepthFactorsUniform,
                             glm::vec2(worldProjection[2][2], worldProjection[3][2]));
        Dispatch(m_program, WeaponMotionStage, width, height);
    }

    void TemporalAntiAliasing::Resolve(SceneFramebuffer& scene, bool hasWeaponLayer)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("TAA resolve");

        const int width = scene.GetWidth();
        const int height = scene.GetHeight();
        ++m_frameIndex;
        if (!m_motion.has_value() || m_motion->GetWidth() != width || m_motion->GetHeight() != height)
            return;

        m_program.Use();
        scene.BindColorTexture(TemporalAntiAliasingSceneTextureUnit);
        scene.BindDepthTexture(TemporalAntiAliasingDepthTextureUnit);
        m_history->Bind(TemporalAntiAliasingHistoryTextureUnit);
        m_motion->Bind(TemporalAntiAliasingMotionTextureUnit);
        m_result->BindAsReadWriteImage(TemporalAntiAliasingTargetImageUnit);
        m_program.SetUniform(TemporalAntiAliasingHasHistoryUniform, m_hasHistory);
        m_program.SetUniform(TemporalAntiAliasingHasWeaponLayerUniform, hasWeaponLayer);
        Dispatch(m_program, ResolveStage, width, height);

        // The result is the picture of this frame for the passes after, and the history of the next (see BeginFrame); the
        // picture drawn this frame is written into next time.
        scene.SwapColorTexture(*m_result);
        m_hasHistory = true;
    }

    void TemporalAntiAliasing::Reset() noexcept
    {
        m_hasHistory = false;
        m_hasPrevious = false;
    }

    TemporalAntiAliasing::TemporalAntiAliasing(GLShaderProgram program) noexcept
        : m_program(std::move(program))
    {}
}
