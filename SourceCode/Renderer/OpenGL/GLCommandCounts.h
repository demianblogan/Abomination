#pragma once

#include <cstdint>

namespace Abomination::Renderer
{
    // How many of the commands the processor pays for most the renderer has sent since the game started: draws (every one
    // is checked and prepared by the driver), changes of the shader program and of the material (its textures and
    // numbers). Counted on the main thread, the only one that draws. GLDebugGroup shows how many of them every pass of a
    // frame sent, as plots of the Tracy profiler (see Tools/Profiling/Capture.ps1), to see where the processor goes.
    struct GLCommandCounts
    {
        std::uint64_t draws = 0;
        std::uint64_t programs = 0;
        std::uint64_t materials = 0;
    };

    void CountDraw() noexcept;
    void CountProgramChange() noexcept;
    void CountMaterialChange() noexcept;

    [[nodiscard]] GLCommandCounts GetGLCommandCounts() noexcept;
}
