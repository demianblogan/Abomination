#include "Application/RenderSweep.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace Abomination
{
    namespace
    {
        // Feeds one measurement frames of 0.25 s (a quarter adds up exactly in floats) until it is counted, the GPU taking
        // GPUMilliseconds on each.
        void RunMeasurement(RenderSweep& sweep, float GPUMilliseconds)
        {
            constexpr int Frames = static_cast<int>((RenderSweep::SettleSeconds + RenderSweep::MeasureSeconds) / 0.25f);
            for (int frame = 0; frame < Frames; ++frame)
                sweep.AddFrame(0.25f, GPUMilliseconds);
        }
    }

    TEST(RenderSweep, EveryStepHasAKeyOfItsOwn)
    {
        const auto steps = GetRenderSweepSteps();
        for (std::size_t a = 0; a < steps.size(); ++a)
            for (std::size_t b = a + 1; b < steps.size(); ++b)
                EXPECT_NE(steps[a].key, steps[b].key);
    }

    TEST(RenderSweep, EverythingOnIsMeasuredBeforeAndAfterEveryStep)
    {
        const std::array<std::string, 2> keys{"parallax", "ao"};
        RenderSweep sweep{Renderer::RenderSettings{}, keys};

        // Everything on, parallax off, everything on, ambient occlusion off, everything on.
        EXPECT_TRUE(sweep.GetSettings().isParallaxEnabled);
        RunMeasurement(sweep, 20.0f);
        EXPECT_FALSE(sweep.GetSettings().isParallaxEnabled);
        RunMeasurement(sweep, 19.0f);
        EXPECT_TRUE(sweep.GetSettings().isParallaxEnabled);
        EXPECT_TRUE(sweep.GetSettings().ambientOcclusion.isEnabled);
        RunMeasurement(sweep, 22.0f);
        EXPECT_FALSE(sweep.GetSettings().ambientOcclusion.isEnabled);
        RunMeasurement(sweep, 15.0f);
        EXPECT_TRUE(sweep.GetSettings().ambientOcclusion.isEnabled);
        EXPECT_FALSE(sweep.IsDone());
        RunMeasurement(sweep, 24.0f);
        ASSERT_TRUE(sweep.IsDone());

        // Parallax against (20 + 22) / 2 = 21, the ambient occlusion against (22 + 24) / 2 = 23.
        ASSERT_EQ(sweep.GetResults().size(), 2u);
        EXPECT_FLOAT_EQ(sweep.GetResults()[0].baselineGPUMilliseconds, 21.0f);
        EXPECT_FLOAT_EQ(sweep.GetResults()[0].baselineSpread, 2.0f);
        EXPECT_FLOAT_EQ(sweep.GetResults()[1].baselineGPUMilliseconds, 23.0f);
        EXPECT_FLOAT_EQ(sweep.GetResults()[1].GPUMilliseconds, 15.0f);
    }

    TEST(RenderSweep, NoKeysMeansEveryStep)
    {
        RenderSweep sweep{Renderer::RenderSettings{}, {}};
        while (!sweep.IsDone())
            RunMeasurement(sweep, 10.0f);

        EXPECT_EQ(sweep.GetResults().size(), GetRenderSweepSteps().size());
    }

    TEST(RenderSweep, FramesWhileAMeasurementSettlesAreNotCounted)
    {
        const std::array<std::string, 1> keys{"fog"};
        RenderSweep sweep{Renderer::RenderSettings{}, keys};

        // Everything on: the settling frames take 50 ms of GPU, the counted ones 10 ms. Then fog off and everything on
        // again at 10 ms: the step saved nothing, so the 50 ms were never counted.
        for (float seconds = 0.0f; seconds < RenderSweep::SettleSeconds; seconds += 0.25f)
            sweep.AddFrame(0.25f, 50.0f);
        for (float seconds = 0.0f; seconds < RenderSweep::MeasureSeconds; seconds += 0.25f)
            sweep.AddFrame(0.25f, 10.0f);
        RunMeasurement(sweep, 10.0f);
        RunMeasurement(sweep, 10.0f);

        ASSERT_EQ(sweep.GetResults().size(), 1u);
        EXPECT_FLOAT_EQ(sweep.GetResults()[0].baselineGPUMilliseconds, 10.0f);
    }

    TEST(RenderSweep, FramesWithoutAMeasurementOfTheGPUCountOnlyForTheFrame)
    {
        const std::array<std::string, 1> keys{"fog"};
        RenderSweep sweep{Renderer::RenderSettings{}, keys};
        bool hasGPU = false;
        while (!sweep.IsDone())
        {
            // Every other frame has a GPU time: the average is of those alone.
            sweep.AddFrame(0.25f, hasGPU ? std::optional<float>(8.0f) : std::nullopt);
            hasGPU = !hasGPU;
        }

        EXPECT_FLOAT_EQ(sweep.GetResults()[0].GPUMilliseconds, 8.0f);
        EXPECT_FLOAT_EQ(sweep.GetResults()[0].frameMilliseconds, 250.0f);
    }

    TEST(RenderSweep, ReportListsTheMostSavedFirst)
    {
        const std::array<std::string, 2> keys{"parallax", "ao"};
        RenderSweep sweep{Renderer::RenderSettings{}, keys};
        RunMeasurement(sweep, 20.0f);
        RunMeasurement(sweep, 19.0f); // parallax saves 1
        RunMeasurement(sweep, 20.0f);
        RunMeasurement(sweep, 15.0f); // the ambient occlusion saves 5
        RunMeasurement(sweep, 20.0f);

        const std::string report = sweep.FormatReport();
        EXPECT_LT(report.find("Ambient occlusion off"), report.find("Parallax off")) << report;
        EXPECT_NE(report.find("GPU 20.00 ms"), std::string::npos) << report;
    }
}
