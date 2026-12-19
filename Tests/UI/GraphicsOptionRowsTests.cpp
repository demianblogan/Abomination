#include "UI/GraphicsOptionRows.h"

#include "Core/Files/SettingsFile.h"
#include "Renderer/RenderSettings.h"

#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

namespace Abomination::UI
{
    namespace
    {
        // The rows by their place on their tab.
        constexpr int FieldOfViewRow = 0;
        constexpr int RenderScaleRow = 1;
        constexpr int UpscalingRow = 2;
        constexpr int ShadowsRow = 0;
        constexpr int AmbientOcclusionRow = 3;
        constexpr int ScreenReflectionsRow = 5;
        constexpr int MotionBlurRow = 1;
    }

    TEST(GraphicsOptionRows, EveryTabHasItsRows)
    {
        EXPECT_EQ(GetGraphicsRowCount(GraphicsTab::View), 4);
        EXPECT_EQ(GetGraphicsRowCount(GraphicsTab::Lighting), 6);
        EXPECT_EQ(GetGraphicsRowCount(GraphicsTab::PostEffects), 6);
        EXPECT_EQ(GetGraphicsRowName(GraphicsTab::Lighting, ShadowsRow), "DYNAMIC SHADOWS");
        EXPECT_EQ(GetGraphicsRowName(GraphicsTab::PostEffects, MotionBlurRow), "MOTION BLUR");
        // A row the tab does not use has no name.
        EXPECT_EQ(GetGraphicsRowName(GraphicsTab::View, 4), "");
    }

    TEST(GraphicsOptionRows, TheFieldOfViewGoesByFive)
    {
        GraphicsOptions options;
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::View, FieldOfViewRow, options).text, "90");
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, FieldOfViewRow, 1, false, options));
        EXPECT_EQ(options.fieldOfView, 95);

        // It stops at 110 with the arrows, and goes round to 80 with Enter.
        options.fieldOfView = 110;
        EXPECT_FALSE(ChangeGraphicsRow(GraphicsTab::View, FieldOfViewRow, 1, false, options));
        EXPECT_FALSE(DescribeGraphicsRow(GraphicsTab::View, FieldOfViewRow, options).canIncrease);
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, FieldOfViewRow, 1, true, options));
        EXPECT_EQ(options.fieldOfView, 80);
    }

    TEST(GraphicsOptionRows, UpscalingIsGreyAtTheFullScale)
    {
        GraphicsOptions options;
        options.renderScale = 100;
        EXPECT_TRUE(DescribeGraphicsRow(GraphicsTab::View, UpscalingRow, options).isDisabled);
        EXPECT_FALSE(ChangeGraphicsRow(GraphicsTab::View, UpscalingRow, -1, false, options));

        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, RenderScaleRow, -1, false, options));
        EXPECT_EQ(options.renderScale, 85);
        EXPECT_FALSE(DescribeGraphicsRow(GraphicsTab::View, UpscalingRow, options).isDisabled);
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, UpscalingRow, -1, false, options));
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::View, UpscalingRow, options).text, "BILINEAR");
    }

    TEST(GraphicsOptionRows, ScreenReflectionsNeedAmbientOcclusion)
    {
        GraphicsOptions options;
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::Lighting, AmbientOcclusionRow, -1, false, options));
        EXPECT_FALSE(options.isAmbientOcclusionEnabled);
        EXPECT_TRUE(DescribeGraphicsRow(GraphicsTab::Lighting, ScreenReflectionsRow, options).isDisabled);
        EXPECT_FALSE(ChangeGraphicsRow(GraphicsTab::Lighting, ScreenReflectionsRow, -1, false, options));
    }

    TEST(GraphicsOptionRows, TheShadowsHaveThreeSteps)
    {
        GraphicsOptions options;
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::Lighting, ShadowsRow, options).text, "MEDIUM");
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::Lighting, ShadowsRow, 1, false, options));
        EXPECT_EQ(options.shadows, GraphicsQuality::High);
        EXPECT_FALSE(ChangeGraphicsRow(GraphicsTab::Lighting, ShadowsRow, 1, false, options));
    }

    TEST(GraphicsOptionRows, AreAppliedToTheRenderer)
    {
        GraphicsOptions options;
        options.shadows = GraphicsQuality::High;
        options.clouds = GraphicsQuality::Low;
        options.renderScale = 75;
        options.antiAliasing = GraphicsAntiAliasing::TAA;
        options.isMotionBlurEnabled = true;
        options.areWaterReflectionsEnabled = false;
        Renderer::RenderSettings settings;
        ApplyGraphicsOptions(options, settings);

        EXPECT_EQ(settings.shadows.mapSize, 2048);
        EXPECT_EQ(settings.shadows.sunMapSize, 4096);
        EXPECT_EQ(settings.clouds.updateParts, 4);
        EXPECT_FLOAT_EQ(settings.clouds.viewStepScale, 0.5f);
        EXPECT_FLOAT_EQ(Renderer::GetActiveRenderScale(settings), 0.75f);
        EXPECT_EQ(Renderer::GetActiveUpscaling(settings), Renderer::Upscaling::FSR);
        EXPECT_EQ(settings.antiAliasing, Renderer::AntiAliasing::TAA);
        EXPECT_TRUE(settings.motionBlur.isEnabled);
        EXPECT_FALSE(settings.reflections.isPlanarEnabled);
    }

    TEST(GraphicsOptions, StartLowerOnAnIntegratedVideoCard)
    {
        const GraphicsOptions own = GetDefaultGraphicsOptions(false);
        EXPECT_EQ(own.renderScale, 100);
        EXPECT_EQ(own.clouds, GraphicsQuality::High);
        EXPECT_TRUE(own.isMotionBlurEnabled);

        const GraphicsOptions integrated = GetDefaultGraphicsOptions(true);
        EXPECT_EQ(integrated.renderScale, 75);
        EXPECT_EQ(integrated.upscaling, GraphicsUpscaling::Bilinear);
        EXPECT_EQ(integrated.clouds, GraphicsQuality::Low);
    }

    TEST(GraphicsOptions, TheFieldOfViewIsAcrossASixteenByNineScreen)
    {
        // 90 degrees across: the half height is 9/16 of the half width, 2 * atan(0.5625) = 58.7 degrees.
        EXPECT_NEAR(glm::degrees(CalculateVerticalFOV(90)), 58.72f, 0.01f);
    }

    TEST(GraphicsOptions, AreWrittenAndReadBack)
    {
        GameOptions written;
        written.graphics.fieldOfView = 105;
        written.graphics.shadows = GraphicsQuality::Low;
        written.graphics.upscaling = GraphicsUpscaling::Bilinear;
        written.graphics.isFilmGrainEnabled = false;
        Core::SettingsFile writer;
        BindGameOptions(writer, written);
        const std::string text = writer.Write();

        GameOptions read;
        Core::SettingsFile reader;
        BindGameOptions(reader, read);
        ASSERT_TRUE(reader.Read(text).has_value());
        EXPECT_EQ(read.graphics, written.graphics);
    }
}
