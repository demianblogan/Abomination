#pragma once

#include "Renderer/RenderSettings.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Abomination
{
    // The render sweep (--sweep): one run of the game that tells what features of the renderer cost at one place. The
    // view stands still (nobody at the controls, no dogs), and the sweep turns one feature off at a time. Every step waits
    // a moment for the frames to settle (a texture made again, the eye adapting), then measures the frames for a few
    // seconds: the time of the whole frame and the time the GPU worked on it.
    //
    // A laptop does not run at one speed for a minute: it heats up, its clocks go down and up again. So everything on is
    // measured before and after every step, and a step is compared with the average of the two measurements around it,
    // taken seconds apart, not with one at the start of the run. How far those two differ is kept too: a saving smaller
    // than that means nothing.

    // One step: a short key to ask for it (--sweep=ao,fog), its name in the report, and what it changes in the settings
    // everything on has.
    struct RenderSweepStep
    {
        std::string_view key;
        std::string_view name;
        void (*change)(Renderer::RenderSettings& settings);
    };

    // All the steps the sweep knows.
    [[nodiscard]] std::span<const RenderSweepStep> GetRenderSweepSteps();

    // The average GPU time of a part of a frame (a pass of FSR 3) over a measurement.
    struct RenderSweepPassTime
    {
        std::string_view name;
        float milliseconds = 0.0f;
    };

    // What one step saved against everything on around it.
    struct RenderSweepResult
    {
        std::string_view name;
        // The parts timed during the step, in their order (empty for most steps).
        std::vector<RenderSweepPassTime> passes;
        float frameMilliseconds = 0.0f;
        float GPUMilliseconds = 0.0f;
        // Everything on, the average of the measurements before and after the step, and how far apart those two were.
        float baselineGPUMilliseconds = 0.0f;
        float baselineSpread = 0.0f;
    };

    class RenderSweep
    {
    public:
        // How long a measurement waits before it counts frames, and how long it counts them (seconds of real time).
        static constexpr float SettleSeconds = 1.0f;
        static constexpr float MeasureSeconds = 2.0f;

        // baseline: the settings everything on means (those the game started with). keys: the steps to measure (see
        // RenderSweepStep::key); empty for all of them. Unknown keys are left out.
        RenderSweep(const Renderer::RenderSettings& baseline, std::span<const std::string> keys);

        // The settings of the current measurement; the game draws with them.
        [[nodiscard]] const Renderer::RenderSettings& GetSettings() const { return m_settings; }

        // After every frame: how long it lasted (seconds) and, if a measurement of the GPU came in, how long the GPU
        // worked on a frame (milliseconds; a frame or two old, which does not matter for an average of seconds). Moves to
        // the next measurement when this one has counted long enough.
        void AddFrame(float frameSeconds, std::optional<float> GPUMilliseconds);

        // A part of a frame timed by the GPU (a pass of FSR 3, see Renderer::Fsr3::TakePassTimes), before AddFrame of the
        // same frame. Counted as the frames are: not while a measurement settles.
        void AddPassTime(std::string_view name, float milliseconds);

        // What the report says above its table: the video card and the size of the screen, for a report sent from
        // another computer.
        void SetDescription(std::string description) { m_description = std::move(description); }

        // All measurements are done: the game can close.
        [[nodiscard]] bool IsDone() const;

        [[nodiscard]] const std::vector<RenderSweepResult>& GetResults() const { return m_results; }

        // The table of the results, the most saved first.
        [[nodiscard]] std::string FormatReport() const;

    private:
        // The averages of one measurement.
        struct Measurement
        {
            float frameMilliseconds = 0.0f;
            float GPUMilliseconds = 0.0f;
            std::vector<RenderSweepPassTime> passes;
        };

        // The sums of one timed part over the current measurement.
        struct PassSum
        {
            std::string_view name;
            double milliseconds = 0.0;
            int count = 0;
        };

        // Measurement number index: the even ones are everything on, the odd ones the steps between them.
        void StartMeasurement(std::size_t index);
        void FinishMeasurement();

        Renderer::RenderSettings m_baseline;
        Renderer::RenderSettings m_settings;
        std::vector<const RenderSweepStep*> m_steps;
        std::vector<Measurement> m_measurements;
        std::vector<RenderSweepResult> m_results;

        // The current measurement: its number, seconds since it started, and the sums of what it counted.
        std::size_t m_index = 0;
        float m_seconds = 0.0f;
        double m_frameSecondsSum = 0.0;
        int m_frameCount = 0;
        double m_GPUMillisecondsSum = 0.0;
        int m_GPUCount = 0;
        std::vector<PassSum> m_passSums;

        std::string m_description;
    };

    // The file the sweep writes its report into, next to the executable (Tools/Profiling/Sweep.ps1 keeps it).
    inline constexpr std::string_view RenderSweepFileName = "Sweep.txt";
}
