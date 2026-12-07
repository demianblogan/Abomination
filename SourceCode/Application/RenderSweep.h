#pragma once

#include "Renderer/RenderSettings.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Abomination
{
    // The render sweep (--sweep): one run of the game that tells what every feature of the renderer costs at one place.
    // The view stands still (nobody at the controls, no dogs), and the sweep goes through its steps: everything on, then
    // one feature off at a time, then everything on again. Every step waits a moment for the frames to settle (a texture
    // made again, the eye adapting), then measures the frames for a few seconds: the time of the whole frame and the time
    // the GPU worked on it. What a feature costs is the GPU time with everything on minus the GPU time with it off.
    // Everything on is measured at the start and at the end: if the two differ, the laptop got hotter (or cooler) during
    // the run, and the differences smaller than that change mean nothing.

    // One step: its name in the report, and what it changes in the settings everything on has.
    struct RenderSweepStep
    {
        std::string_view name;
        void (*change)(Renderer::RenderSettings& settings);
    };

    // The steps, in order: the first and the last change nothing.
    [[nodiscard]] std::span<const RenderSweepStep> GetRenderSweepSteps();

    // The averages of one step.
    struct RenderSweepResult
    {
        std::string_view name;
        float frameMilliseconds = 0.0f;
        float GPUMilliseconds = 0.0f;
    };

    class RenderSweep
    {
    public:
        // How long a step waits before it measures, and how long it measures (seconds of real time).
        static constexpr float SettleSeconds = 1.5f;
        static constexpr float MeasureSeconds = 3.0f;

        // baseline: the settings everything on means (those the game started with).
        explicit RenderSweep(const Renderer::RenderSettings& baseline);

        // The settings of the current step; the game draws with them.
        [[nodiscard]] const Renderer::RenderSettings& GetSettings() const { return m_settings; }

        // After every frame: how long it lasted (seconds) and, if a measurement of the GPU came in, how long the GPU
        // worked on a frame (milliseconds; it is a frame or two old, which does not matter for an average of seconds).
        // Moves to the next step when this one has measured long enough.
        void AddFrame(float frameSeconds, std::optional<float> GPUMilliseconds);

        // All steps are measured: the game can close.
        [[nodiscard]] bool IsDone() const;

        [[nodiscard]] const std::vector<RenderSweepResult>& GetResults() const { return m_results; }

        // The table of the results: per step the frame, the GPU time and what the step saved against everything on (the
        // average of the first and the last step), the most saved first.
        [[nodiscard]] std::string FormatReport() const;

    private:
        void StartStep(std::size_t step);

        Renderer::RenderSettings m_baseline;
        Renderer::RenderSettings m_settings;
        std::size_t m_step = 0;
        std::vector<RenderSweepResult> m_results;

        // The current step: seconds since it started, and the sums of what it measured.
        float m_stepSeconds = 0.0f;
        double m_frameSecondsSum = 0.0;
        int m_frameCount = 0;
        double m_GPUMillisecondsSum = 0.0;
        int m_GPUCount = 0;
    };

    // The file the sweep writes its report into, next to the executable (Tools/Profiling/Sweep.ps1 keeps it).
    inline constexpr std::string_view RenderSweepFileName = "Sweep.txt";
}
