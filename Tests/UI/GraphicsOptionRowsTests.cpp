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
        constexpr int UpscalingRow = 1;
        constexpr int RenderScaleRow = 2;
        constexpr int AntiAliasingRow = 3;
        constexpr int TextureSmoothingRow = 4;
        constexpr int ShadowsRow = 0;
        constexpr int AmbientOcclusionRow = 2;
        constexpr int ScreenReflectionsRow = 4;
        constexpr int MotionBlurRow = 1;
    }

    TEST(GraphicsOptionRows, EveryTabHasItsRows)
    {
        EXPECT_EQ(GetGraphicsRowCount(GraphicsTab::View), 5);
        EXPECT_EQ(GetGraphicsRowCount(GraphicsTab::Lighting), 5);
        EXPECT_EQ(GetGraphicsRowCount(GraphicsTab::PostEffects), 5);
        EXPECT_EQ(GetGraphicsRowName(GraphicsTab::Lighting, ShadowsRow), "DYNAMIC SHADOWS");
        EXPECT_EQ(GetGraphicsRowName(GraphicsTab::PostEffects, MotionBlurRow), "MOTION BLUR");
        // A row the tab does not use has no name.
        EXPECT_EQ(GetGraphicsRowName(GraphicsTab::View, 5), "");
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

    TEST(GraphicsOptionRows, UpscalingComesBeforeTheRenderScale)
    {
        EXPECT_EQ(GetGraphicsRowName(GraphicsTab::View, UpscalingRow), "UPSCALING");
        EXPECT_EQ(GetGraphicsRowName(GraphicsTab::View, RenderScaleRow), "RENDER SCALE");

        GraphicsOptions options;
        options.renderScale = 100;
        EXPECT_FALSE(DescribeGraphicsRow(GraphicsTab::View, UpscalingRow, options).isDisabled);
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, UpscalingRow, -1, false, options));
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::View, UpscalingRow, options).text, "BILINEAR");
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, RenderScaleRow, -1, false, options));
        EXPECT_EQ(options.renderScale, 85);
    }

    TEST(GraphicsOptionRows, Fsr3OffersItsPresetsAndSmoothsTheEdges)
    {
        GraphicsOptions options;
        options.upscaling = GraphicsUpscaling::FSR;
        options.renderScale = 75;
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, UpscalingRow, 1, false, options));
        EXPECT_EQ(options.upscaling, GraphicsUpscaling::FSR3);
        // 75% is not a preset: the closest one, QUALITY.
        EXPECT_EQ(options.renderScale, 67);
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::View, RenderScaleRow, options).text, "QUALITY 67%");

        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, RenderScaleRow, -1, false, options));
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::View, RenderScaleRow, options).text, "BALANCED 59%");
        options.renderScale = 33;
        const OptionRowView fastest = DescribeGraphicsRow(GraphicsTab::View, RenderScaleRow, options);
        EXPECT_EQ(fastest.text, "ULTRA PERF. 33%");
        EXPECT_FALSE(fastest.canDecrease);
        options.renderScale = 100;
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::View, RenderScaleRow, options).text, "NATIVE AA 100%");

        const OptionRowView antiAliasing = DescribeGraphicsRow(GraphicsTab::View, AntiAliasingRow, options);
        EXPECT_TRUE(antiAliasing.isDisabled);
        EXPECT_EQ(antiAliasing.text, "FSR 3.1");
        EXPECT_FALSE(ChangeGraphicsRow(GraphicsTab::View, AntiAliasingRow, 1, false, options));

        // Back to FSR 1.0 the scale moves among the plain ones: 33% is below them all.
        options.renderScale = 33;
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, UpscalingRow, -1, false, options));
        EXPECT_EQ(options.renderScale, 50);
        EXPECT_FALSE(DescribeGraphicsRow(GraphicsTab::View, AntiAliasingRow, options).isDisabled);
    }

    TEST(GraphicsOptionRows, ScreenReflectionsNeedAmbientOcclusion)
    {
        GraphicsOptions options;
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::Lighting, AmbientOcclusionRow, -1, false, options));
        EXPECT_FALSE(options.isAmbientOcclusionEnabled);
        EXPECT_TRUE(DescribeGraphicsRow(GraphicsTab::Lighting, ScreenReflectionsRow, options).isDisabled);
        EXPECT_FALSE(ChangeGraphicsRow(GraphicsTab::Lighting, ScreenReflectionsRow, -1, false, options));
    }

    TEST(GraphicsOptionRows, TheTexturesAreCrispUntilSmoothed)
    {
        GraphicsOptions options;
        EXPECT_EQ(GetGraphicsRowName(GraphicsTab::View, TextureSmoothingRow), "TEXTURE SMOOTHING");
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::View, TextureSmoothingRow, options).text, "OFF");
        Renderer::RenderSettings settings;
        ApplyGraphicsOptions(options, settings);
        EXPECT_FALSE(settings.areTexturesSmoothed);

        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::View, TextureSmoothingRow, 1, false, options));
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::View, TextureSmoothingRow, options).text, "ON");
        ApplyGraphicsOptions(options, settings);
        EXPECT_TRUE(settings.areTexturesSmoothed);
    }

    TEST(GraphicsOptionRows, TheShadowsHaveThreeStepsAndOff)
    {
        GraphicsOptions options;
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::Lighting, ShadowsRow, options).text, "MEDIUM");
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::Lighting, ShadowsRow, 1, false, options));
        EXPECT_EQ(options.shadows, GraphicsQuality::High);
        EXPECT_FALSE(ChangeGraphicsRow(GraphicsTab::Lighting, ShadowsRow, 1, false, options));

        // Round to the other end: no shadows at all; and back, they are there again.
        Renderer::RenderSettings settings;
        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::Lighting, ShadowsRow, 1, true, options));
        EXPECT_EQ(DescribeGraphicsRow(GraphicsTab::Lighting, ShadowsRow, options).text, "OFF");
        ApplyGraphicsOptions(options, settings);
        EXPECT_FALSE(settings.shadows.isEnabled);
        EXPECT_FALSE(settings.shadows.isSunEnabled);
        EXPECT_FALSE(settings.shadows.isWeaponEnabled);

        EXPECT_TRUE(ChangeGraphicsRow(GraphicsTab::Lighting, ShadowsRow, 1, false, options));
        ApplyGraphicsOptions(options, settings);
        EXPECT_TRUE(settings.shadows.isEnabled);
        EXPECT_TRUE(settings.shadows.isSunEnabled);
        EXPECT_TRUE(settings.shadows.isWeaponEnabled);
        EXPECT_EQ(settings.shadows.mapSize, 512);
        EXPECT_EQ(settings.shadows.sunMapSize, 1024);
    }

    TEST(GraphicsOptionRows, AreAppliedToTheRenderer)
    {
        GraphicsOptions options;
        options.shadows = GraphicsQuality::High;
        options.renderScale = 75;
        options.antiAliasing = GraphicsAntiAliasing::TAA;
        options.isMotionBlurEnabled = true;
        options.areWaterReflectionsEnabled = false;
        Renderer::RenderSettings settings;
        ApplyGraphicsOptions(options, settings);

        EXPECT_EQ(settings.shadows.mapSize, 2048);
        EXPECT_EQ(settings.shadows.sunMapSize, 4096);
        EXPECT_FLOAT_EQ(Renderer::GetActiveRenderScale(settings), 0.75f);
        EXPECT_EQ(Renderer::GetActiveUpscaling(settings), Renderer::Upscaling::FSR);
        EXPECT_EQ(settings.antiAliasing, Renderer::AntiAliasing::TAA);
        EXPECT_FALSE(settings.isFsr3Enabled);
        EXPECT_TRUE(settings.motionBlur.isEnabled);
        EXPECT_FALSE(settings.reflections.isPlanarEnabled);

        options.upscaling = GraphicsUpscaling::FSR3;
        options.renderScale = 33;
        ApplyGraphicsOptions(options, settings);
        EXPECT_TRUE(settings.isFsr3Enabled);
        EXPECT_FLOAT_EQ(Renderer::GetActiveRenderScale(settings), 0.33f);
    }

    TEST(GraphicsOptions, StartLowerOnAnIntegratedVideoCard)
    {
        const GraphicsOptions own = GetDefaultGraphicsOptions(false);
        EXPECT_EQ(own.renderScale, 100);
        EXPECT_TRUE(own.isMotionBlurEnabled);

        const GraphicsOptions integrated = GetDefaultGraphicsOptions(true);
        EXPECT_EQ(integrated.renderScale, 100);
        EXPECT_EQ(integrated.upscaling, GraphicsUpscaling::Bilinear);
        EXPECT_EQ(integrated.antiAliasing, GraphicsAntiAliasing::TAA);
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
        written.graphics.upscaling = GraphicsUpscaling::FSR3;
        written.graphics.isFilmGrainEnabled = false;
        written.graphics.areTexturesSmoothed = true;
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
