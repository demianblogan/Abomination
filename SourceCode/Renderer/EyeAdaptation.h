#pragma once

#include "Renderer/OpenGL/GLBuffer.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/RenderSettings.h"

#include <array>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>

namespace Abomination::Renderer
{
    class SceneFramebuffer;

    // Eye adaptation (auto exposure): the exposure follows how bright the frame is, like the eye that gets used to the dark
    // inside the chapel and is dazzled for a moment back outside. Everything stays on the GPU: the CPU never waits for
    // a number of the frame, it only starts the compute shaders. A frame, after the scene and before Present:
    //
    //   1. LuminanceHistogram.comp  counts the pixels of the scene into 256 bins of brightness (log2, "stops")
    //   2. EyeAdaptation.comp       finds their average, the exposure that brings it a part of the way to the brightness
    //                               of the courtyard, and moves the exposure kept on the GPU towards it
    //
    // and Present multiplies the scene by it (see BindState). Requires a current OpenGL context. Move-only.
    class EyeAdaptation
    {
    public:
        static constexpr int BinCount = 256;

        // The brightness the histogram covers, in stops (log2 of the linear value): from 2^-12 (0.0002, a corner the
        // lamps barely reach) to 2^4 (16, the core of a flame); bin 0 holds everything darker. 16 stops over 255 bins:
        // about 16 bins per stop.
        static constexpr float MinimumStops = -12.0f;
        static constexpr float MaximumStops = 4.0f;

        using Histogram = std::array<std::uint32_t, BinCount>;

        // What EyeAdaptation.comp keeps between frames, in stops (the layout of its buffer Exposure): the exposure the frame
        // is shown with, the one it moves towards, and the average brightness of the frame it was found from.
        struct State
        {
            float adaptedStops = 0.0f;
            float targetStops = 0.0f;
            float averageStops = 0.0f;
            float unused = 0.0f;
        };

        // Loads the compute shader from its file and creates the buffer of the histogram. On failure the compiler log.
        // Loads the compute shaders from their files and creates the buffers. On failure the compiler log.
        [[nodiscard]] static std::expected<EyeAdaptation, std::string> Create(
            const std::filesystem::path& histogramShaderPath, const std::filesystem::path& adaptationShaderPath);

        // Counts the pixels of the scene of this frame and moves the exposure towards what they ask for, as far as
        // deltaTime (seconds since the last frame) allows. After the scene is drawn, before Present. Does nothing while
        // settings are off; switched on again, it jumps to the exposure of the frame, like the first frame.
        void Update(const SceneFramebuffer& scene, const EyeAdaptationSettings& settings, float deltaTime);

        // The histogram of the last Update, for the Post effects window. Reading it back makes the CPU wait until the GPU has
        // finished the frame so far: only for debugging, never in the game itself.
        [[nodiscard]] Histogram ReadHistogram() const;

        // Binds the buffer of the state for a shader that reads the exposure (Present.frag) at
        // EyeAdaptationStateStorageBinding.
        void BindState() const;

        // The exposure and the average brightness of the last Update, for the Post effects window; slow like ReadHistogram.
        [[nodiscard]] State ReadState() const;

    private:
        EyeAdaptation(GLShaderProgram histogramProgram, GLShaderProgram adaptationProgram, GLBuffer histogram,
                      GLBuffer state) noexcept;

        GLShaderProgram m_histogramProgram;
        GLShaderProgram m_adaptationProgram;
        GLBuffer m_histogram;
        GLBuffer m_state;

        // The next Update jumps to the exposure of the frame instead of moving towards it: at the start nothing was
        // adapted yet.
        bool m_isResetDue = true;
    };
}
