#include "UI/GameOptions.h"

#include "Core/Files/SettingsFile.h"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace Abomination::UI
{
    namespace
    {
        // In the order of the values of the enums (see Core::SettingsFile::Bind).
        constexpr std::array<std::string_view, 3> ScreenModeNames = {"windowed", "borderless", "fullscreen"};
        constexpr std::array<std::string_view, 3> VSyncModeNames = {"off", "on", "adaptive"};
        constexpr std::array<std::string_view, 3> QualityNames = {"low", "medium", "high"};
        constexpr std::array<std::string_view, 2> UpscalingNames = {"bilinear", "fsr"};
    }

    void BindGameOptions(Core::SettingsFile& file, GameOptions& options)
    {
        DisplayOptions& display = options.display;
        file.Bind("display.window_mode", display.windowMode, ScreenModeNames);
        file.Bind("display.width", display.resolution.width);
        file.Bind("display.height", display.resolution.height);
        file.Bind("display.vsync", display.vSync, VSyncModeNames);
        file.Bind("display.fps_limit", display.fpsLimit);
        file.Bind("display.show_fps", display.isFPSShown);
        file.Bind("display.brightness", display.brightness);

        GraphicsOptions& graphics = options.graphics;
        file.Bind("graphics.field_of_view", graphics.fieldOfView);
        file.Bind("graphics.render_scale", graphics.renderScale);
        file.Bind("graphics.upscaling", graphics.upscaling, UpscalingNames);
        file.Bind("graphics.fxaa", graphics.isFXAAEnabled);
        file.Bind("graphics.shadows", graphics.shadows, QualityNames);
        file.Bind("graphics.clouds", graphics.clouds, QualityNames);
        file.Bind("graphics.light_shafts", graphics.areLightShaftsEnabled);
        file.Bind("graphics.ambient_occlusion", graphics.isAmbientOcclusionEnabled);
        file.Bind("graphics.water_reflections", graphics.areWaterReflectionsEnabled);
        file.Bind("graphics.screen_reflections", graphics.areScreenReflectionsEnabled);
        file.Bind("graphics.bloom", graphics.isBloomEnabled);
        file.Bind("graphics.motion_blur", graphics.isMotionBlurEnabled);
        file.Bind("graphics.vignette", graphics.isVignetteEnabled);
        file.Bind("graphics.chromatic_aberration", graphics.isChromaticAberrationEnabled);
        file.Bind("graphics.color_grading", graphics.isColorGradingEnabled);
        file.Bind("graphics.film_grain", graphics.isFilmGrainEnabled);

        AudioOptions& audio = options.audio;
        file.Bind("audio.master", audio.master);
        file.Bind("audio.music", audio.music);
        file.Bind("audio.effects", audio.effects);
        file.Bind("audio.monsters", audio.monsters);
        file.Bind("audio.voice", audio.voice);
        file.Bind("audio.ambient", audio.ambient);
        file.Bind("audio.interface", audio.interfaceSounds);
    }

    GraphicsOptions GetDefaultGraphicsOptions(bool isIntegratedGPU)
    {
        GraphicsOptions options;
        if (isIntegratedGPU)
        {
            options.renderScale = 75;
            options.upscaling = GraphicsUpscaling::Bilinear;
            options.clouds = GraphicsQuality::Low;
        }
        return options;
    }

    float GetVolume(int steps)
    {
        // Example: 5 of 10 steps -> 0.5 squared = 0.25, a quarter of the loudness (12 dB quieter), which the ear hears as
        // about half as loud.
        const float share = static_cast<float>(std::clamp(steps, 0, OptionStepCount)) / static_cast<float>(OptionStepCount);
        return share * share;
    }

    float CalculateVerticalFOV(int horizontalDegrees)
    {
        // Across a 16:9 screen the half width is tan(horizontal / 2) at a distance of 1 from the eye, the half height
        // 9/16 of that; the vertical angle is twice the angle of that half height. Example: 90 degrees across -> half
        // width 1, half height 0.5625, vertical 2 * atan(0.5625) = 58.7 degrees.
        const float halfWidth = std::tan(glm::radians(static_cast<float>(horizontalDegrees)) * 0.5f);
        return 2.0f * std::atan(halfWidth * 9.0f / 16.0f);
    }

    float GetBrightnessStops(int brightness)
    {
        // A step is a fifth of a stop either way from the middle.
        const int step = std::clamp(brightness, 0, OptionStepCount);
        return static_cast<float>(step - OptionStepCount / 2) / static_cast<float>(OptionStepCount / 2);
    }

}
