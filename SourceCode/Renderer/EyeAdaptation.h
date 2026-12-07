#pragma once

#include "Renderer/OpenGL/GLBuffer.h"
#include "Renderer/OpenGL/GLShaderProgram.h"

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
    //
    // (the average brightness and the exposure it asks for come with the next steps of the branch). Requires a current
    // OpenGL context. Move-only.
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

        // Loads the compute shader from its file and creates the buffer of the histogram. On failure the compiler log.
        [[nodiscard]] static std::expected<EyeAdaptation, std::string> Create(const std::filesystem::path& histogramShaderPath);

        // Counts the pixels of the scene of this frame. After the scene is drawn, before Present.
        void Update(const SceneFramebuffer& scene);

        // The histogram of the last Update, for the Renderer window. Reading it back makes the CPU wait until the GPU has
        // finished the frame so far: only for debugging, never in the game itself.
        [[nodiscard]] Histogram ReadHistogram() const;

    private:
        EyeAdaptation(GLShaderProgram histogramProgram, GLBuffer histogram) noexcept;

        GLShaderProgram m_histogramProgram;
        GLBuffer m_histogram;
    };
}
