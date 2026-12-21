#pragma once

#include <array>
#include <optional>

namespace Abomination::Renderer
{
    // How long the GPU worked on whole frames, without the profiler: for the render sweep (see Application/RenderSweep.h),
    // which compares the frame with one feature off against the frame with everything on, in a Release build without
    // Tracy connected.
    //
    // The GPU draws later than the CPU asks, so the time is measured with OpenGL timestamp queries: the GPU writes its
    // clock into one query when it reaches Begin and into another when it reaches End. The results are ready a frame or
    // two later, so the timer keeps a ring of pairs and Collect reads the oldest pair that is done. Requires a current
    // OpenGL context; not copyable (it owns the query objects), movable (the moved-from timer owns none).
    class GPUFrameTimer
    {
    public:
        GPUFrameTimer();
        ~GPUFrameTimer();

        GPUFrameTimer(const GPUFrameTimer&) = delete;
        GPUFrameTimer& operator=(const GPUFrameTimer&) = delete;
        GPUFrameTimer(GPUFrameTimer&& other) noexcept;
        GPUFrameTimer& operator=(GPUFrameTimer&& other) noexcept;

        // Around the drawing of one frame: Begin before its first command, End after its last (before the swap).
        void Begin();
        void End();

        // The milliseconds of the oldest frame the GPU has finished and that was not read yet; empty if none is ready.
        [[nodiscard]] std::optional<float> Collect();

    private:
        // Eight frames in flight: a driver queues up to about three, and the passes of FSR 3 (see Renderer::Fsr3) are
        // read right after they are sent, before the GPU got to them.
        static constexpr int RingSize = 8;

        std::array<unsigned, RingSize * 2> m_queries{};
        int m_nextWritten = 0; // the pair Begin writes next
        int m_nextRead = 0;    // the oldest pair not read yet
    };
}
