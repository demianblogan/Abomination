#include "UI/OptionPictures.h"

#include "UI/GraphicsOptionRows.h"

#include <array>
#include <format>

namespace Abomination::UI
{
    namespace
    {
        // The pictures of one row: the beginning of the names of its images, the ends of them and the words under the
        // picture for every value, and which value the options have.
        struct PictureRow
        {
            std::string_view row;
            std::string_view image;
            std::span<const std::string_view> endings;
            std::span<const std::string_view> values;
            std::size_t (*choose)(const GameOptions& options);
        };

        constexpr std::array<std::string_view, 2> SwitchEndings = {"Off", "On"};
        constexpr std::array<std::string_view, 2> SwitchValues = {"OFF", "ON"};

        constexpr std::array<std::string_view, 3> AntiAliasingEndings = {"Off", "FXAA", "TAA"};
        constexpr std::array<std::string_view, 3> AntiAliasingValues = {"OFF", "FXAA", "TAA"};
        constexpr std::array<std::string_view, 4> QualityEndings = {"Off", "Low", "Medium", "High"};
        constexpr std::array<std::string_view, 4> QualityValues = {"OFF", "LOW", "MEDIUM", "HIGH"};
        // In the order of CrosshairColor.
        constexpr std::array<std::string_view, 4> ColorEndings = {"White", "Yellow", "Green", "Cyan"};
        constexpr std::array<std::string_view, 4> ColorValues = {"WHITE", "YELLOW", "GREEN", "CYAN"};
        // In the order of Platform::VSyncMode; adaptive looks like on.
        constexpr std::array<std::string_view, 3> VSyncEndings = {"Off", "On", "On"};
        constexpr std::array<std::string_view, 3> VSyncValues = {"OFF", "ON", "ADAPTIVE"};
        constexpr std::array<std::string_view, 1> Fsr3Only = {"FSR 3.1"};
        constexpr std::array<std::string_view, 3> UpscalingValues = {"BILINEAR", "FSR 1.0", "FSR 3.1"};
        // In the order of GetRenderScales.
        constexpr std::array<std::string_view, 5> ScaleValues = {"50%", "67%", "75%", "85%", "100%"};
        constexpr std::array<std::string_view, 5> Fsr3ScaleValues = {"33%", "50%", "59%", "67%", "100%"};

        // The picture of an upscaling at a render scale (see the scene "upscaling" of Application/HintPictures.cpp).
        std::string GetUpscalingImage(GraphicsUpscaling upscaling, int scale)
        {
            const std::string_view name = upscaling == GraphicsUpscaling::FSR3  ? "FSR3At"
                                          : upscaling == GraphicsUpscaling::FSR ? "FSR"
                                                                                : "Bilinear";
            return std::format("Images/Hints/Upscaling{}{}.jpg", name, scale);
        }

        constexpr std::array<PictureRow, 17> PictureRows = {{
            {"V-SYNC", "VSync", VSyncEndings, VSyncValues,
             [](const GameOptions& options) { return static_cast<std::size_t>(options.display.vSync); }},
            {"ANTI-ALIASING", "AntiAliasing", AntiAliasingEndings, AntiAliasingValues,
             [](const GameOptions& options) { return static_cast<std::size_t>(options.graphics.antiAliasing); }},
            {"TEXTURE SMOOTHING", "TextureSmoothing", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.graphics.areTexturesSmoothed ? 1 : 0; }},
            {"DYNAMIC SHADOWS", "DynamicShadows", QualityEndings, QualityValues,
             [](const GameOptions& options) { return static_cast<std::size_t>(options.graphics.shadows); }},
            {"LIGHT SHAFTS", "LightShafts", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.graphics.areLightShaftsEnabled ? 1 : 0; }},
            {"AMBIENT OCCLUSION", "AmbientOcclusion", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.graphics.isAmbientOcclusionEnabled ? 1 : 0; }},
            {"WATER REFLECTIONS", "WaterReflections", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.graphics.areWaterReflectionsEnabled ? 1 : 0; }},
            // Without ambient occlusion there are none, whatever the row says (it is grey then).
            {"SURFACE REFLECTIONS", "ScreenReflections", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t
             {
                 return options.graphics.areScreenReflectionsEnabled && options.graphics.isAmbientOcclusionEnabled ? 1 : 0;
             }},
            {"BLOOM", "Bloom", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.graphics.isBloomEnabled ? 1 : 0; }},
            {"MOTION BLUR", "MotionBlur", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.graphics.isMotionBlurEnabled ? 1 : 0; }},
            {"CHROMATIC ABERRATION", "ChromaticAberration", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t
             { return options.graphics.isChromaticAberrationEnabled ? 1 : 0; }},
            {"PAIN EFFECTS", "PainEffects", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.gameplay.arePainEffectsEnabled ? 1 : 0; }},
            {"ITEM OUTLINES", "ItemOutlines", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.gameplay.arePickupOutlinesShown ? 1 : 0; }},
            {"HUD", "HUD", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.gameplay.isHUDShown ? 1 : 0; }},
            {"CROSSHAIR", "Crosshair", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.gameplay.isCrosshairShown ? 1 : 0; }},
            {"CROSSHAIR COLOR", "CrosshairColor", ColorEndings, ColorValues,
             [](const GameOptions& options) { return static_cast<std::size_t>(options.gameplay.crosshairColor); }},
            {"HIT MARKERS", "HitMarkers", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t { return options.gameplay.areHitMarkersShown ? 1 : 0; }},
        }};
    }

    std::optional<OptionPicture> FindOptionPicture(std::string_view rowName, const GameOptions& options)
    {
        const GraphicsOptions& graphics = options.graphics;
        if (rowName == "UPSCALING")
        {
            // All three at half the size, which all of them offer: at 100% there would be nothing to stretch, and no
            // difference to see.
            constexpr int ComparedScale = 50;
            return OptionPicture{.image = GetUpscalingImage(graphics.upscaling, ComparedScale),
                                 .values = UpscalingValues,
                                 .chosen = static_cast<std::size_t>(graphics.upscaling)};
        }
        if (rowName == "RENDER SCALE")
        {
            // As the upscaling chosen in the row above shows it.
            const std::size_t chosen = FindRenderScaleIndex(graphics);
            const bool isFsr3 = graphics.upscaling == GraphicsUpscaling::FSR3;
            return OptionPicture{.image = GetUpscalingImage(graphics.upscaling, GetRenderScales(graphics.upscaling)[chosen]),
                                 .values = isFsr3 ? Fsr3ScaleValues : ScaleValues,
                                 .chosen = chosen};
        }
        // FSR 3.1 smooths the edges itself, the row is grey and says so.
        if (rowName == "ANTI-ALIASING" && graphics.upscaling == GraphicsUpscaling::FSR3)
            return OptionPicture{.image = GetUpscalingImage(GraphicsUpscaling::FSR3, 100), .values = Fsr3Only, .chosen = 0};

        for (const PictureRow& row : PictureRows)
        {
            if (row.row != rowName)
                continue;
            const std::size_t chosen = row.choose(options);
            return OptionPicture{.image = std::format("Images/Hints/{}{}.jpg", row.image, row.endings[chosen]),
                                 .values = row.values,
                                 .chosen = chosen};
        }
        return std::nullopt;
    }
}
