#include "UI/GraphicsOptionRows.h"

#include "Renderer/RenderSettings.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <span>
#include <string>

namespace Abomination::UI
{
    namespace
    {
        // Every row of every tab, the tabs one after another.
        enum Row
        {
            FieldOfViewRow,
            UpscalingRow,
            RenderScaleRow,
            AntiAliasingRow,
            ShadowsRow,
            CloudsRow,
            LightShaftsRow,
            AmbientOcclusionRow,
            WaterReflectionsRow,
            ScreenReflectionsRow,
            BloomRow,
            MotionBlurRow,
            VignetteRow,
            ChromaticAberrationRow,
            ColorGradingRow,
            FilmGrainRow,
            RowCount,
        };

        // The first row of every tab and how many it has.
        constexpr std::array<int, GraphicsTabCount> FirstRows = {FieldOfViewRow, ShadowsRow, BloomRow};
        constexpr std::array<int, GraphicsTabCount> RowCounts = {4, 6, 6};

        // The fields of view offered (degrees across a 16:9 screen): 80 to 110 by 5.
        constexpr int MinFieldOfView = 80;
        constexpr int MaxFieldOfView = 110;
        constexpr int FieldOfViewStep = 5;
        constexpr int FieldOfViewCount = (MaxFieldOfView - MinFieldOfView) / FieldOfViewStep + 1;

        // The render scales offered (percent of the screen). 67 is two thirds: a 1080 screen drawn at 720.
        constexpr std::array<int, 5> RenderScales = {50, 67, 75, 85, 100};

        // With FSR 3 its presets instead (AMD's ratios: 1.5, 1.7, 2 and 3 times smaller across), from the fastest.
        constexpr std::array<int, 5> Fsr3RenderScales = {33, 50, 59, 67, 100};
        // AMD's names. ULTRA PERFORMANCE in full does not fit the value of a row.
        constexpr std::array<std::string_view, 5> Fsr3PresetTexts = {
            "ULTRA PERF. 33%", "PERFORMANCE 50%", "BALANCED 59%", "QUALITY 67%", "NATIVE AA 100%"};

        constexpr std::array<std::string_view, 3> QualityTexts = {"LOW", "MEDIUM", "HIGH"};
        constexpr std::array<std::string_view, 3> UpscalingTexts = {"BILINEAR", "FSR 1.0", "FSR 3.1"};
        constexpr std::array<std::string_view, 3> AntiAliasingTexts = {"OFF", "FXAA", "TAA"};

        struct RowText
        {
            std::string_view name;
            std::string_view hint;
        };

        // In the order of Row.
        constexpr std::array<RowText, RowCount> Texts = {{
            {"FIELD OF VIEW", "How wide the eyes see, in degrees across the screen. Wider shows more around, narrower "
                              "brings things closer."},
            {"UPSCALING", "How a smaller picture is stretched over the screen. Bilinear: smoothly, then sharpened, cheap. "
                          "FSR 1.0: along the edges, sharper. FSR 3.1: over several frames, smoothing the edges too; "
                          "almost as sharp as the full size."},
            {"RENDER SCALE", "How large the picture of the world is drawn before it is stretched over the screen. Less "
                             "is faster and softer; the menus and the HUD stay sharp. With FSR 3.1, its presets."},
            {"ANTI-ALIASING", "Smooths the stairs of the edges. FXAA: cheap, in one picture. TAA: over several frames, "
                              "smoother, also the thinnest edges. With FSR 3.1, FSR 3.1 smooths them."},
            {"DYNAMIC SHADOWS", "How sharp the shadows of the flashlight, of the weapon and of what moves in the sun are. "
                                "The shadows of the walls are always there."},
            {"CLOUDS", "How finely the clouds are drawn. Lower is faster; the sky stays the same."},
            {"LIGHT SHAFTS", "The beams of the sun through the windows and the fog."},
            {"AMBIENT OCCLUSION", "The darkness in the corners and the creases, where the light from around hardly "
                                  "reaches."},
            {"WATER REFLECTIONS", "The world mirrored in the water. Off, the water reflects only a rough picture of the "
                                  "place."},
            {"SCREEN REFLECTIONS", "What puddles and blood reflect of what is on the screen. Only with ambient occlusion "
                                   "on."},
            {"BLOOM", "The light of torches, of stained glass and of the sun spreading softly around them."},
            {"MOTION BLUR", "The picture blurs a little as the eyes turn quickly."},
            {"VIGNETTE", "The corners of the screen a little darker."},
            {"CHROMATIC ABERRATION", "The colors split apart for a moment after a blow."},
            {"COLOR GRADING", "The colors of the episode: colder, greener, paler, as purgatory is."},
            {"FILM GRAIN", "A fine grain over the picture, like an old film."},
        }};

        // The row of a tab among all of them; RowCount if the tab has no such row.
        Row FindRow(GraphicsTab tab, int row)
        {
            const auto index = static_cast<std::size_t>(tab);
            if (index >= FirstRows.size() || row < 0 || row >= RowCounts[index])
                return RowCount;
            return static_cast<Row>(FirstRows[index] + row);
        }

        // The option of a row that is only on or off; nullptr for the others.
        bool* FindSwitch(Row row, GraphicsOptions& options)
        {
            switch (row)
            {
                case LightShaftsRow:
                    return &options.areLightShaftsEnabled;
                case AmbientOcclusionRow:
                    return &options.isAmbientOcclusionEnabled;
                case WaterReflectionsRow:
                    return &options.areWaterReflectionsEnabled;
                case ScreenReflectionsRow:
                    return &options.areScreenReflectionsEnabled;
                case BloomRow:
                    return &options.isBloomEnabled;
                case MotionBlurRow:
                    return &options.isMotionBlurEnabled;
                case VignetteRow:
                    return &options.isVignetteEnabled;
                case ChromaticAberrationRow:
                    return &options.isChromaticAberrationEnabled;
                case ColorGradingRow:
                    return &options.isColorGradingEnabled;
                case FilmGrainRow:
                    return &options.isFilmGrainEnabled;
                default:
                    return nullptr;
            }
        }

        // The option of a row of three steps of quality; nullptr for the others.
        GraphicsQuality* FindQuality(Row row, GraphicsOptions& options)
        {
            if (row == ShadowsRow)
                return &options.shadows;
            if (row == CloudsRow)
                return &options.clouds;
            return nullptr;
        }

        // Whether a row is grey now: what it changes does not count with the other options as they are.
        bool IsDisabled(Row row, const GraphicsOptions& options)
        {
            if (row == AntiAliasingRow)
                return options.upscaling == GraphicsUpscaling::FSR3;
            if (row == ScreenReflectionsRow)
                return !options.isAmbientOcclusionEnabled;
            return false;
        }

        // A value moved a step among count values: wrapping round, or stopping at the ends.
        int Step(int value, int step, int count, bool wraps)
        {
            if (wraps)
                return ((value + step) % count + count) % count;
            return std::clamp(value + step, 0, count - 1);
        }

        // The render scales the upscaling offers: its presets for FSR 3, the plain ones for the others.
        std::span<const int> GetRenderScales(GraphicsUpscaling upscaling)
        {
            if (upscaling == GraphicsUpscaling::FSR3)
                return Fsr3RenderScales;
            return RenderScales;
        }

        // The place of a render scale among those offered, or of the closest one (a scale written into the file by hand,
        // or one of the other upscaling).
        int FindRenderScale(std::span<const int> scales, int scale)
        {
            int best = 0;
            for (int index = 1; index < static_cast<int>(scales.size()); ++index)
                if (std::abs(scales[static_cast<std::size_t>(index)] - scale) <
                    std::abs(scales[static_cast<std::size_t>(best)] - scale))
                    best = index;
            return best;
        }

        // The render scale offered closest to that of the options.
        int GetOfferedRenderScale(const GraphicsOptions& options)
        {
            const std::span<const int> scales = GetRenderScales(options.upscaling);
            return scales[static_cast<std::size_t>(FindRenderScale(scales, options.renderScale))];
        }

        int FindFieldOfView(int degrees)
        {
            return std::clamp((degrees - MinFieldOfView + FieldOfViewStep / 2) / FieldOfViewStep, 0, FieldOfViewCount - 1);
        }

        OptionRowView Carousel(std::string_view text, int index, int count, bool isDisabled)
        {
            if (isDisabled)
                return {.text = std::string(text), .isDisabled = true};
            return {.text = std::string(text), .canDecrease = index > 0, .canIncrease = index < count - 1};
        }
    }

    int GetGraphicsRowCount(GraphicsTab tab)
    {
        const auto index = static_cast<std::size_t>(tab);
        return index < RowCounts.size() ? RowCounts[index] : 0;
    }

    std::string_view GetGraphicsRowName(GraphicsTab tab, int row)
    {
        const Row found = FindRow(tab, row);
        return found == RowCount ? std::string_view() : Texts[static_cast<std::size_t>(found)].name;
    }

    OptionRowView DescribeGraphicsRow(GraphicsTab tab, int row, const GraphicsOptions& options)
    {
        const Row found = FindRow(tab, row);
        const bool isDisabled = IsDisabled(found, options);
        // The finders take the options to change; describing only reads them.
        GraphicsOptions copy = options;
        if (const bool* value = FindSwitch(found, copy))
            return Carousel(*value ? "ON" : "OFF", *value ? 1 : 0, 2, isDisabled);
        if (const GraphicsQuality* quality = FindQuality(found, copy))
        {
            const auto index = static_cast<int>(*quality);
            return Carousel(QualityTexts[static_cast<std::size_t>(index)], index, 3, isDisabled);
        }
        switch (found)
        {
            case FieldOfViewRow:
            {
                const int index = FindFieldOfView(options.fieldOfView);
                return Carousel(std::to_string(MinFieldOfView + index * FieldOfViewStep), index, FieldOfViewCount, false);
            }
            case RenderScaleRow:
            {
                const std::span<const int> scales = GetRenderScales(options.upscaling);
                const int index = FindRenderScale(scales, options.renderScale);
                const auto count = static_cast<int>(scales.size());
                if (options.upscaling == GraphicsUpscaling::FSR3)
                    return Carousel(Fsr3PresetTexts[static_cast<std::size_t>(index)], index, count, false);
                return Carousel(std::to_string(scales[static_cast<std::size_t>(index)]) + "%", index, count, false);
            }
            case UpscalingRow:
            {
                const auto index = static_cast<int>(options.upscaling);
                return Carousel(UpscalingTexts[static_cast<std::size_t>(index)], index, 3, false);
            }
            case AntiAliasingRow:
            {
                // FSR 3 smooths the edges itself: the row says so, grey.
                if (isDisabled)
                    return Carousel("FSR 3.1", 0, 1, true);
                const auto index = static_cast<int>(options.antiAliasing);
                return Carousel(AntiAliasingTexts[static_cast<std::size_t>(index)], index, 3, false);
            }
            default:
                return {};
        }
    }

    bool ChangeGraphicsRow(GraphicsTab tab, int row, int step, bool wraps, GraphicsOptions& options)
    {
        const Row found = FindRow(tab, row);
        if (found == RowCount || IsDisabled(found, options))
            return false;

        const GraphicsOptions old = options;
        if (bool* value = FindSwitch(found, options))
            *value = Step(*value ? 1 : 0, step, 2, wraps) == 1;
        else if (GraphicsQuality* quality = FindQuality(found, options))
            *quality = static_cast<GraphicsQuality>(Step(static_cast<int>(*quality), step, 3, wraps));
        else if (found == FieldOfViewRow)
            options.fieldOfView =
                MinFieldOfView + Step(FindFieldOfView(options.fieldOfView), step, FieldOfViewCount, wraps) * FieldOfViewStep;
        else if (found == RenderScaleRow)
        {
            const std::span<const int> scales = GetRenderScales(options.upscaling);
            options.renderScale = scales[static_cast<std::size_t>(
                Step(FindRenderScale(scales, options.renderScale), step, static_cast<int>(scales.size()), wraps))];
        }
        else if (found == UpscalingRow)
        {
            // The render scale moves to the closest one the new upscaling offers (67% stays QUALITY, 75% becomes it).
            options.upscaling = static_cast<GraphicsUpscaling>(Step(static_cast<int>(options.upscaling), step, 3, wraps));
            options.renderScale = GetOfferedRenderScale(options);
        }
        else if (found == AntiAliasingRow)
            options.antiAliasing =
                static_cast<GraphicsAntiAliasing>(Step(static_cast<int>(options.antiAliasing), step, 3, wraps));
        return options != old;
    }

    OptionHint GetGraphicsRowHint(GraphicsTab tab, int row)
    {
        const Row found = FindRow(tab, row);
        if (found == RowCount)
            return {};
        const RowText& text = Texts[static_cast<std::size_t>(found)];
        return {.title = text.name, .text = text.hint};
    }

    void ApplyGraphicsOptions(const GraphicsOptions& options, Renderer::RenderSettings& settings)
    {
        // VIEW. The field of view is the camera's (see CalculateVerticalFOV): the application sets it on the player.
        // The render scale as the row shows it (one written into the file by hand moves to the closest offered).
        Renderer::GetActiveRenderScale(settings) = static_cast<float>(GetOfferedRenderScale(options)) / 100.0f;
        const bool isFSR = options.upscaling == GraphicsUpscaling::FSR;
        Renderer::GetActiveUpscaling(settings) = isFSR ? Renderer::Upscaling::FSR : Renderer::Upscaling::Sharpened;
        // FSR 3 takes the place of the anti-aliasing and of the stretching of Present (see Renderer::Fsr3).
        settings.isFsr3Enabled = options.upscaling == GraphicsUpscaling::FSR3;
        static_assert(static_cast<int>(GraphicsAntiAliasing::TAA) == static_cast<int>(Renderer::AntiAliasing::TAA));
        // In the same order: Off is None.
        settings.antiAliasing = static_cast<Renderer::AntiAliasing>(options.antiAliasing);

        // LIGHTING. The shadow maps of the flashlight and of the sun twice as large every step: Medium is 1024 and 2048
        // texels a side (4 MB and 16 MB of depth), High four times as many texels as Medium.
        const auto shadows = static_cast<int>(options.shadows);
        settings.shadows.mapSize = 512 << shadows;
        settings.shadows.sunMapSize = 1024 << shadows;

        // The clouds: how many steps their walk takes through the layer and towards the sun (fewer: coarser, the
        // edges noisier before the frames average them out), and in how many parts the map is computed, one a frame.
        switch (options.clouds)
        {
            case GraphicsQuality::Low:
                settings.clouds.viewStepScale = 0.5f;
                settings.clouds.sunSteps = 4;
                settings.clouds.updateParts = 4;
                break;
            case GraphicsQuality::Medium:
                settings.clouds.viewStepScale = 0.75f;
                settings.clouds.sunSteps = 5;
                settings.clouds.updateParts = 4;
                break;
            case GraphicsQuality::High:
                settings.clouds.viewStepScale = 1.0f;
                settings.clouds.sunSteps = 6;
                settings.clouds.updateParts = 2;
                break;
        }

        settings.shadows.areLightShaftsEnabled = options.areLightShaftsEnabled;
        settings.ambientOcclusion.isEnabled = options.isAmbientOcclusionEnabled;
        settings.reflections.isPlanarEnabled = options.areWaterReflectionsEnabled;
        settings.reflections.isScreenSpaceEnabled = options.areScreenReflectionsEnabled;

        // POST EFFECTS.
        settings.bloom.isEnabled = options.isBloomEnabled;
        settings.motionBlur.isEnabled = options.isMotionBlurEnabled;
        settings.film.isVignetteEnabled = options.isVignetteEnabled;
        settings.film.isChromaticAberrationEnabled = options.isChromaticAberrationEnabled;
        settings.colorGrade.isEnabled = options.isColorGradingEnabled;
        settings.film.isGrainEnabled = options.isFilmGrainEnabled;
    }
}
