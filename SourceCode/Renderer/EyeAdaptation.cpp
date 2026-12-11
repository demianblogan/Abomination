#include "Renderer/EyeAdaptation.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/SceneFramebuffer.h"

#include <glad/gl.h>

#include <span>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The size of a work group of LuminanceHistogram.comp along x and y (local_size_x, local_size_y): 16 x 16 = 256, one
        // invocation per bin.
        constexpr int HistogramGroupSize = 16;

        // The shader counts every second pixel along x and along y.
        constexpr int PixelStep = 2;
    }

    std::expected<EyeAdaptation, std::string> EyeAdaptation::Create(const std::filesystem::path& histogramShaderPath,
                                                                    const std::filesystem::path& adaptationShaderPath)
    {
        std::expected<GLShaderProgram, std::string> histogramProgram =
            GLShaderProgram::CreateComputeFromFile(histogramShaderPath);
        if (!histogramProgram.has_value())
            return std::unexpected(histogramProgram.error());
        std::expected<GLShaderProgram, std::string> adaptationProgram =
            GLShaderProgram::CreateComputeFromFile(adaptationShaderPath);
        if (!adaptationProgram.has_value())
            return std::unexpected(adaptationProgram.error());

        // Their contents change every frame; the GPU fills them, the CPU only clears the histogram and reads both back for
        // the window. The state starts at 0 stops (the first Update replaces it anyway).
        GLBuffer histogram = GLBuffer::CreateDynamic(sizeof(Histogram));
        GLBuffer state = GLBuffer::CreateDynamic(sizeof(State));
        state.Clear();
        return EyeAdaptation(std::move(*histogramProgram), std::move(*adaptationProgram), std::move(histogram),
                             std::move(state));
    }

    void EyeAdaptation::Update(const SceneFramebuffer& scene, const EyeAdaptationSettings& settings, float deltaTime)
    {
        PROFILE_ZONE();

        // Switched off, nothing is counted; switched on again, the exposure of that frame is taken at once.
        if (!settings.isEnabled)
        {
            m_isResetDue = true;
            return;
        }

        PROFILE_GPU_ZONE("Eye adaptation");

        // The counts of the last frame are thrown away: the histogram is of this frame only.
        m_histogram.Clear();

        m_histogramProgram.Use();
        scene.BindColorTexture(SceneColorTextureUnit);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, LuminanceHistogramStorageBinding, m_histogram.GetID());
        m_histogramProgram.SetUniform(HistogramMinimumStopsUniform, MinimumStops);
        m_histogramProgram.SetUniform(HistogramInverseStopRangeUniform, 1.0f / (MaximumStops - MinimumStops));

        // One invocation per counted pixel (every second along each axis), in groups of 16 x 16, rounded up: the shader
        // skips the invocations past the edge.
        constexpr int PixelsPerGroup = HistogramGroupSize * PixelStep;
        glDispatchCompute((scene.GetWidth() + PixelsPerGroup - 1) / PixelsPerGroup,
                          (scene.GetHeight() + PixelsPerGroup - 1) / PixelsPerGroup, 1);

        // What reads the counts later must see all of them: other shaders (the storage barrier) and reading the buffer
        // back to the CPU (the update barrier).
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);

        // One group walks the 256 bins and moves the exposure (see EyeAdaptation.comp).
        m_adaptationProgram.Use();
        BindState();
        m_adaptationProgram.SetUniform(AdaptationMinimumStopsUniform, MinimumStops);
        m_adaptationProgram.SetUniform(AdaptationStopRangeUniform, MaximumStops - MinimumStops);
        m_adaptationProgram.SetUniform(AdaptationDarkestIgnoredUniform, settings.darkestIgnored);
        m_adaptationProgram.SetUniform(AdaptationBrightestIgnoredUniform, settings.brightestIgnored);
        m_adaptationProgram.SetUniform(AdaptationMinimumExposureUniform, settings.minimumStops);
        m_adaptationProgram.SetUniform(AdaptationMaximumExposureUniform, settings.maximumStops);
        m_adaptationProgram.SetUniform(AdaptationSpeedToLightUniform, settings.speedToLight);
        m_adaptationProgram.SetUniform(AdaptationSpeedToDarkUniform, settings.speedToDark);
        m_adaptationProgram.SetUniform(AdaptationDeltaTimeUniform, deltaTime);
        m_adaptationProgram.SetUniform(AdaptationIsResetUniform, m_isResetDue);
        m_adaptationProgram.SetUniform(AdaptationReferenceStopsUniform, settings.referenceStops);
        m_adaptationProgram.SetUniform(AdaptationStrengthUniform, settings.strength);
        glDispatchCompute(1, 1, 1);
        m_isResetDue = false;

        // The Present pass reads the exposure in a shader, the Post effects window reads it back.
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
    }

    EyeAdaptation::Histogram EyeAdaptation::ReadHistogram() const
    {
        Histogram histogram{};
        m_histogram.Read(std::as_writable_bytes(std::span(histogram)));
        return histogram;
    }

    void EyeAdaptation::BindState() const
    {
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, EyeAdaptationStateStorageBinding, m_state.GetID());
    }

    EyeAdaptation::State EyeAdaptation::ReadState() const
    {
        State state;
        m_state.Read(std::as_writable_bytes(std::span(&state, 1)));
        return state;
    }

    EyeAdaptation::EyeAdaptation(GLShaderProgram histogramProgram, GLShaderProgram adaptationProgram, GLBuffer histogram,
                                 GLBuffer state) noexcept
        : m_histogramProgram(std::move(histogramProgram))
        , m_adaptationProgram(std::move(adaptationProgram))
        , m_histogram(std::move(histogram))
        , m_state(std::move(state))
    {}
}
