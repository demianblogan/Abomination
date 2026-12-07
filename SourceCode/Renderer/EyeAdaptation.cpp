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

    std::expected<EyeAdaptation, std::string> EyeAdaptation::Create(const std::filesystem::path& histogramShaderPath)
    {
        std::expected<GLShaderProgram, std::string> program = GLShaderProgram::CreateComputeFromFile(histogramShaderPath);
        if (!program.has_value())
            return std::unexpected(program.error());

        // Its contents change every frame; the GPU fills it, the CPU only clears it and reads it back for the window.
        GLBuffer histogram = GLBuffer::CreateDynamic(sizeof(Histogram));
        return EyeAdaptation(std::move(*program), std::move(histogram));
    }

    void EyeAdaptation::Update(const SceneFramebuffer& scene)
    {
        PROFILE_ZONE();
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
    }

    EyeAdaptation::Histogram EyeAdaptation::ReadHistogram() const
    {
        Histogram histogram{};
        m_histogram.Read(std::as_writable_bytes(std::span(histogram)));
        return histogram;
    }

    EyeAdaptation::EyeAdaptation(GLShaderProgram histogramProgram, GLBuffer histogram) noexcept
        : m_histogramProgram(std::move(histogramProgram))
        , m_histogram(std::move(histogram))
    {}
}
