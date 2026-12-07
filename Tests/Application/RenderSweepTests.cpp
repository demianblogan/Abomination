#include "Application/RenderSweep.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <string>

namespace Abomination
{
    namespace
    {
        // Feeds a step frames of 0.1 s until it is measured, the GPU taking GPUMilliseconds on each.
        void RunStep(RenderSweep& sweep, float GPUMilliseconds)
        {
            const std::size_t resultsBefore = sweep.GetResults().size();
            while (sweep.GetResults().size() == resultsBefore && !sweep.IsDone())
                sweep.AddFrame(0.1f, GPUMilliseconds);
        }
    }

    TEST(RenderSweep, FirstAndLastStepsChangeNothing)
    {
        const Renderer::RenderSettings baseline;
        const auto steps = GetRenderSweepSteps();
        ASSERT_GE(steps.size(), 3u);

        Renderer::RenderSettings first = baseline;
        steps.front().change(first);
        Renderer::RenderSettings last = baseline;
        steps.back().change(last);

        EXPECT_EQ(first.isParallaxEnabled, baseline.isParallaxEnabled);
        EXPECT_EQ(first.renderScale, baseline.renderScale);
        EXPECT_EQ(last.shadingView, baseline.shadingView);
        EXPECT_EQ(last.ambientOcclusion.isEnabled, baseline.ambientOcclusion.isEnabled);
    }

    TEST(RenderSweep, EveryStepStartsFromTheBaselineAndChangesOnlyItsFeature)
    {
        RenderSweep sweep{Renderer::RenderSettings{}};
        EXPECT_TRUE(sweep.GetSettings().isParallaxEnabled);

        RunStep(sweep, 10.0f);
        // The second step turns parallax off; the third turns parallax back on and the ambient occlusion off.
        EXPECT_FALSE(sweep.GetSettings().isParallaxEnabled);
        RunStep(sweep, 10.0f);
        EXPECT_TRUE(sweep.GetSettings().isParallaxEnabled);
        EXPECT_FALSE(sweep.GetSettings().ambientOcclusion.isEnabled);
    }

    TEST(RenderSweep, FramesWhileTheStepSettlesAreNotCounted)
    {
        RenderSweep sweep{Renderer::RenderSettings{}};

        // The settling frames take 50 ms of GPU, the measured ones 10 ms: only the 10 ms make the average. Frames of
        // 0.25 s add up exactly in floats (a quarter is a power of two), so 6 of them end exactly at the 1.5 s of settling.
        static_assert(RenderSweep::SettleSeconds == 1.5f);
        for (int frame = 0; frame < 6; ++frame)
            sweep.AddFrame(0.25f, 50.0f);
        RunStep(sweep, 10.0f);

        ASSERT_EQ(sweep.GetResults().size(), 1u);
        EXPECT_NEAR(sweep.GetResults()[0].GPUMilliseconds, 10.0f, 1e-3f);
        EXPECT_NEAR(sweep.GetResults()[0].frameMilliseconds, 100.0f, 1e-2f);
    }

    TEST(RenderSweep, FramesWithoutAMeasurementOfTheGPUCountOnlyForTheFrame)
    {
        RenderSweep sweep{Renderer::RenderSettings{}};
        bool hasGPU = false;
        while (sweep.GetResults().empty())
        {
            // Every other frame has a GPU time: the average is of those alone.
            sweep.AddFrame(0.1f, hasGPU ? std::optional<float>(8.0f) : std::nullopt);
            hasGPU = !hasGPU;
        }

        EXPECT_NEAR(sweep.GetResults()[0].GPUMilliseconds, 8.0f, 1e-3f);
    }

    TEST(RenderSweep, ReportsWhatEachStepSavedAgainstTheAverageOfBothBaselines)
    {
        RenderSweep sweep{Renderer::RenderSettings{}};
        const std::size_t stepCount = GetRenderSweepSteps().size();

        // Everything on: 20 ms at the start, 22 at the end (average 21); the steps between: 15 ms, so each saved 6.
        RunStep(sweep, 20.0f);
        for (std::size_t step = 1; step + 1 < stepCount; ++step)
            RunStep(sweep, 15.0f);
        EXPECT_FALSE(sweep.IsDone());
        RunStep(sweep, 22.0f);
        ASSERT_TRUE(sweep.IsDone());

        const std::string report = sweep.FormatReport();
        EXPECT_NE(report.find("GPU 21.00 ms"), std::string::npos) << report;
        EXPECT_NE(report.find("+2.00 ms"), std::string::npos) << report;
        EXPECT_NE(report.find("6.00\n"), std::string::npos) << report;
    }
}
