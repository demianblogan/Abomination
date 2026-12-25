#include "UI/GameOptions.h"

#include "Core/Files/SettingsFile.h"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <string>
#include <system_error>
#include <string_view>

namespace Abomination::UI
{
    namespace
    {
        // In the order of the values of the enums (see Core::SettingsFile::Bind).
        constexpr std::array<std::string_view, 3> ScreenModeNames = {"windowed", "borderless", "fullscreen"};
        constexpr std::array<std::string_view, 3> VSyncModeNames = {"off", "on", "adaptive"};
        constexpr std::array<std::string_view, 4> QualityNames = {"off", "low", "medium", "high"};
        constexpr std::array<std::string_view, 3> UpscalingNames = {"bilinear", "fsr", "fsr3"};
        constexpr std::array<std::string_view, 3> AntiAliasingNames = {"off", "fxaa", "taa"};
        constexpr std::array<std::string_view, 3> WheelModeNames = {"off", "next_previous", "previous_next"};
        constexpr std::array<std::string_view, 4> CrosshairColorNames = {"white", "yellow", "green", "cyan"};
        constexpr std::array<std::string_view, LanguageCount> LanguageNames = {"english"};

        // The names of the rebindable actions in the file, in the order of RebindableActions.
        constexpr std::array<std::string_view, RebindableActions.size()> ActionNames = {
            "move_forward", "move_backward", "move_left", "move_right", "jump",
            "attack",       "flashlight",    "weapon_wheel", "axe",      "shotgun",
            "letters"};

        // A bound input as the file keeps it: "none", "key 26" (the scancode: W) or "mouse 1" (the left button).
        std::string WriteInput(const BoundInput& input)
        {
            if (const Input::Key* key = std::get_if<Input::Key>(&input))
                return std::format("key {}", static_cast<int>(*key));
            if (const Input::MouseButton* button = std::get_if<Input::MouseButton>(&input))
                return std::format("mouse {}", static_cast<int>(*button));
            return "none";
        }

        bool ReadInput(std::string_view text, BoundInput& input)
        {
            int number = 0;
            const auto readNumber = [&number](std::string_view digits)
            {
                const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), number);
                return error == std::errc() && end == digits.data() + digits.size();
            };
            if (text == "none")
                input = std::monostate();
            else if (text.starts_with("key ") && readNumber(text.substr(4)) && number > 0 &&
                     number < static_cast<int>(Input::KeyCount))
                input = static_cast<Input::Key>(number);
            else if (text.starts_with("mouse ") && readNumber(text.substr(6)) && number >= 1 && number <= 5)
                input = static_cast<Input::MouseButton>(number);
            else
                return false;
            return true;
        }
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
        file.Bind("graphics.anti_aliasing", graphics.antiAliasing, AntiAliasingNames);
        // Before TAA the row was only FXAA on or off (0.5).
        file.BindRetired("graphics.fxaa",
                         [&graphics](std::string_view value)
                         {
                             if (value != "true" && value != "false")
                                 return false;
                             graphics.antiAliasing = value == "true" ? GraphicsAntiAliasing::FXAA : GraphicsAntiAliasing::Off;
                             return true;
                         });
        file.Bind("graphics.texture_smoothing", graphics.areTexturesSmoothed);
        file.Bind("graphics.shadows", graphics.shadows, QualityNames);
        file.Bind("graphics.light_shafts", graphics.areLightShaftsEnabled);
        file.Bind("graphics.ambient_occlusion", graphics.isAmbientOcclusionEnabled);
        file.Bind("graphics.water_reflections", graphics.areWaterReflectionsEnabled);
        file.Bind("graphics.screen_reflections", graphics.areScreenReflectionsEnabled);
        file.Bind("graphics.bloom", graphics.isBloomEnabled);
        file.Bind("graphics.motion_blur", graphics.isMotionBlurEnabled);
        file.Bind("graphics.vignette", graphics.isVignetteEnabled);
        file.Bind("graphics.chromatic_aberration", graphics.isChromaticAberrationEnabled);
        file.Bind("graphics.film_grain", graphics.isFilmGrainEnabled);
        // COLOR GRADING was an option until 0.6: the grade is the look of an episode, not the player's choice. An old file
        // is read past it, and the value is forgotten.
        file.BindRetired("graphics.color_grading",
                         [](std::string_view value) { return value == "true" || value == "false"; });

        // So was CLOUDS, their quality: nobody could tell LOW from HIGH, so they are drawn as at LOW for everyone.
        file.BindRetired("graphics.clouds",
                         [](std::string_view value) { return std::ranges::contains(QualityNames, value); });

        AudioOptions& audio = options.audio;
        file.Bind("audio.master", audio.master);
        file.Bind("audio.music", audio.music);
        file.Bind("audio.effects", audio.effects);
        file.Bind("audio.monsters", audio.monsters);
        file.Bind("audio.voice", audio.voice);
        file.Bind("audio.ambient", audio.ambient);
        file.Bind("audio.interface", audio.interfaceSounds);

        file.Bind("language", options.language, LanguageNames);

        GameplayOptions& gameplay = options.gameplay;
        file.Bind("gameplay.screen_shake", gameplay.isScreenShakeEnabled);
        file.Bind("gameplay.weapon_sway", gameplay.isWeaponSwayEnabled);
        file.Bind("gameplay.landing_dip", gameplay.isLandingDipEnabled);
        file.Bind("gameplay.pain_effects", gameplay.arePainEffectsEnabled);
        file.Bind("gameplay.hud", gameplay.isHUDShown);
        file.Bind("gameplay.crosshair", gameplay.isCrosshairShown);
        file.Bind("gameplay.crosshair_color", gameplay.crosshairColor, CrosshairColorNames);
        file.Bind("gameplay.hit_markers", gameplay.areHitMarkersShown);
        file.Bind("gameplay.pickup_outlines", gameplay.arePickupOutlinesShown);

        MouseOptions& mouse = options.controls.mouse;
        file.Bind("mouse.sensitivity", mouse.sensitivity);
        file.Bind("mouse.invert_y", mouse.isYInverted);
        file.Bind("mouse.smoothing", mouse.isSmoothed);
        file.Bind("mouse.wheel", mouse.wheel, WheelModeNames);

        GamepadOptions& gamepad = options.controls.gamepad;
        file.Bind("gamepad.sensitivity", gamepad.sensitivity);
        file.Bind("gamepad.invert_y", gamepad.isYInverted);
        file.Bind("gamepad.dead_zone", gamepad.deadZone);
        file.Bind("gamepad.aim_assist", gamepad.isAimAssistEnabled);
        file.Bind("gamepad.vibration", gamepad.vibration);
        file.Bind("gamepad.swap_sticks", gamepad.areSticksSwapped);

        // Every action: its primary and its alternate input ("keys.jump = key 44", "keys.jump_alternate = none").
        for (std::size_t action = 0; action < RebindableActions.size(); ++action)
            for (std::size_t column = 0; column < 2; ++column)
            {
                BoundInput& input = options.controls.keys[action][column];
                const std::string name = std::format("keys.{}{}", ActionNames[action], column == 0 ? "" : "_alternate");
                file.BindText(name, [&input] { return WriteInput(input); },
                              [&input](std::string_view text) { return ReadInput(text, input); });
            }
    }

    KeyBindings GetDefaultKeyBindings()
    {
        using Input::Key;
        KeyBindings keys{};
        const std::array<BoundInput, RebindableActions.size()> primary = {
            Key::W, Key::S, Key::A, Key::D, Key::Space, Input::MouseButton::Left, Key::F, Key::Q, Key::Digit1, Key::Digit2,
            Key::L};
        for (std::size_t action = 0; action < keys.size(); ++action)
            keys[action][0] = primary[action];
        return keys;
    }

    GraphicsOptions GetDefaultGraphicsOptions(bool isIntegratedGPU)
    {
        GraphicsOptions options;
        // On the Intel UHD of the laptop the passes of FSR 3.1 took 8.4 ms of a frame, more than a smaller scene saved: the
        // full size, smoothed by TAA.
        if (isIntegratedGPU)
        {
            options.upscaling = GraphicsUpscaling::Bilinear;
            options.antiAliasing = GraphicsAntiAliasing::TAA;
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
