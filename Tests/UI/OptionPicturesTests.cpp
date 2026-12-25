#include "UI/OptionPictures.h"

#include "Application/HintPictures.h"
#include "UI/GraphicsOptionRows.h"

#include <gtest/gtest.h>

#include <format>
#include <set>
#include <string>
#include <string_view>

namespace Abomination::UI
{
    TEST(OptionPictures, TheValueChosenIsShown)
    {
        GameOptions options;
        options.graphics.isChromaticAberrationEnabled = true;
        const std::optional<OptionPicture> on = FindOptionPicture("CHROMATIC ABERRATION", options);
        ASSERT_TRUE(on.has_value());
        EXPECT_EQ(on->image, "Images/Hints/ChromaticAberrationOn.jpg");
        EXPECT_EQ(on->values[on->chosen], "ON");

        options.graphics.isChromaticAberrationEnabled = false;
        const std::optional<OptionPicture> off = FindOptionPicture("CHROMATIC ABERRATION", options);
        ASSERT_TRUE(off.has_value());
        EXPECT_EQ(off->image, "Images/Hints/ChromaticAberrationOff.jpg");
        EXPECT_EQ(off->values[off->chosen], "OFF");
    }

    // Every picture the menu can ask for is one the game takes (see Application/HintPictures.h), and the other way round.
    TEST(OptionPictures, EveryPictureTakenIsShownAndEveryPictureShownIsTaken)
    {
        std::set<std::string> shown;
        const auto show = [&shown](std::string_view row, const GameOptions& options)
        {
            const std::optional<OptionPicture> picture = FindOptionPicture(row, options);
            ASSERT_TRUE(picture.has_value()) << row;
            EXPECT_LT(picture->chosen, picture->values.size()) << row;
            shown.insert(picture->image);
        };
        for (const GraphicsUpscaling upscaling :
             {GraphicsUpscaling::Bilinear, GraphicsUpscaling::FSR, GraphicsUpscaling::FSR3})
            for (const int scale : GetRenderScales(upscaling))
            {
                GameOptions options;
                options.graphics.upscaling = upscaling;
                options.graphics.renderScale = scale;
                show("UPSCALING", options);
                show("RENDER SCALE", options);
                show("ANTI-ALIASING", options);
            }
        for (const GraphicsAntiAliasing antiAliasing :
             {GraphicsAntiAliasing::Off, GraphicsAntiAliasing::FXAA, GraphicsAntiAliasing::TAA})
        {
            GameOptions options;
            options.graphics.antiAliasing = antiAliasing;
            show("ANTI-ALIASING", options);
        }
        for (const bool isOn : {false, true})
        {
            GameOptions options;
            options.graphics.isChromaticAberrationEnabled = isOn;
            options.graphics.areTexturesSmoothed = isOn;
            options.graphics.areLightShaftsEnabled = isOn;
            options.graphics.isAmbientOcclusionEnabled = isOn;
            options.graphics.areWaterReflectionsEnabled = isOn;
            options.graphics.areScreenReflectionsEnabled = isOn;
            options.graphics.isBloomEnabled = isOn;
            options.graphics.isMotionBlurEnabled = isOn;
            options.gameplay.arePainEffectsEnabled = isOn;
            options.gameplay.arePickupOutlinesShown = isOn;
            options.gameplay.isHUDShown = isOn;
            options.gameplay.isCrosshairShown = isOn;
            options.gameplay.areHitMarkersShown = isOn;
            for (const std::string_view row : {"CHROMATIC ABERRATION", "LIGHT SHAFTS", "AMBIENT OCCLUSION",
                                               "WATER REFLECTIONS", "SURFACE REFLECTIONS", "BLOOM", "MOTION BLUR",
                                               "TEXTURE SMOOTHING", "PAIN EFFECTS", "ITEM OUTLINES", "HUD",
                                               "CROSSHAIR", "HIT MARKERS"})
                show(row, options);
        }
        for (const GraphicsQuality quality :
             {GraphicsQuality::Off, GraphicsQuality::Low, GraphicsQuality::Medium, GraphicsQuality::High})
        {
            GameOptions options;
            options.graphics.shadows = quality;
            show("DYNAMIC SHADOWS", options);
        }

        for (const CrosshairColor color :
             {CrosshairColor::White, CrosshairColor::Yellow, CrosshairColor::Green, CrosshairColor::Cyan})
        {
            GameOptions options;
            options.gameplay.crosshairColor = color;
            show("CROSSHAIR COLOR", options);
        }

        for (const Platform::VSyncMode mode :
             {Platform::VSyncMode::Off, Platform::VSyncMode::On, Platform::VSyncMode::Adaptive})
        {
            GameOptions options;
            options.display.vSync = mode;
            show("V-SYNC", options);
        }

        std::set<std::string> taken;
        for (const HintScene& scene : GetHintScenes())
            for (const HintPicture& picture : scene.pictures)
                taken.insert(std::format("Images/Hints/{}.jpg", picture.file));
        EXPECT_EQ(shown, taken);
    }

    TEST(OptionPictures, ARowSeenAtOnceBehindTheMenuHasNone)
    {
        for (const std::string_view row :
             {"FIELD OF VIEW", "VIGNETTE", "FILM GRAIN", "BRIGHTNESS", "MASTER VOLUME", ""})
            EXPECT_FALSE(FindOptionPicture(row, GameOptions()).has_value()) << row;
    }
}
