#pragma once

#include "Input/Action.h"
#include "Input/Keyboard.h"
#include "Input/Mouse.h"
#include "Platform/ScreenMode.h"
#include "Platform/VSyncMode.h"
#include "Platform/WindowSizing.h"

#include <array>
#include <variant>

namespace Abomination::Core
{
    class SettingsFile;
}

namespace Abomination::UI
{
    // The number of steps of a setting shown as a bar of diamonds (brightness): 0..10, the middle (5) the usual value.
    inline constexpr int OptionStepCount = 10;

    // The options of the Display page (see DisplayOptionRows).
    struct DisplayOptions
    {
        Platform::ScreenMode windowMode = Platform::ScreenMode::Borderless;

        // In pixels: the size of the window (windowed) or the mode of the monitor (fullscreen); borderless always uses
        // the desktop. 0 x 0 until the game has chosen one (the desktop, or the size of a window by default).
        Platform::WindowSize resolution;

        Platform::VSyncMode vSync = Platform::VSyncMode::On;

        // Frames a second at most; 0 for no limit.
        int fpsLimit = 0;

        bool isFPSShown = false;

        // Steps of OptionStepCount (see GetBrightnessStops).
        int brightness = OptionStepCount / 2;
    };

    // Off or three steps of quality: of the shadows that move (see GraphicsOptionRows).
    enum class GraphicsQuality
    {
        Off,
        Low,
        Medium,
        High,
    };

    // How a picture drawn smaller than the screen is stretched over it: smoothly and then sharpened (the renderer's
    // Upscaling::Sharpened), by FSR 1.0 (Upscaling::FSR), or by FSR 3 over several frames (RenderSettings::isFsr3Enabled),
    // which smooths the edges too, in place of the anti-aliasing. Plain bilinear is left to the console.
    enum class GraphicsUpscaling
    {
        Bilinear,
        FSR,
        FSR3,
    };

    // How the stairs of the edges are smoothed: not at all, by FXAA or by TAA (the renderer's AntiAliasing).
    enum class GraphicsAntiAliasing
    {
        Off,
        FXAA,
        TAA,
    };

    // The options of the Graphics page, on its three tabs (see GraphicsOptionRows). The defaults are those of a
    // video card of its own; one built into the processor starts lower (see GetDefaultGraphicsOptions).
    struct GraphicsOptions
    {
        // VIEW. The field of view in degrees across a 16:9 screen (a wider screen sees more at the sides, see
        // CalculateVerticalFOV); the size the world is drawn at, in percent of the screen; how it is stretched over it.
        int fieldOfView = 90;
        int renderScale = 100;
        GraphicsUpscaling upscaling = GraphicsUpscaling::FSR;
        GraphicsAntiAliasing antiAliasing = GraphicsAntiAliasing::FXAA;
        bool areTexturesSmoothed = false;

        // LIGHTING.
        GraphicsQuality shadows = GraphicsQuality::Medium;
        bool areLightShaftsEnabled = true;
        bool isAmbientOcclusionEnabled = true;
        bool areWaterReflectionsEnabled = true;
        // Only with ambient occlusion: the reflections read the depth it prepares.
        bool areScreenReflectionsEnabled = true;

        // POST EFFECTS.
        bool isBloomEnabled = true;
        bool isMotionBlurEnabled = true;
        bool isVignetteEnabled = true;
        bool isChromaticAberrationEnabled = true;
        bool isFilmGrainEnabled = true;

        bool operator==(const GraphicsOptions&) const = default;
    };

    // The options of the Audio page (see AudioOptionRows): the volume of everything, then of every group of sounds (see
    // Audio::SoundGroup), each in steps of OptionStepCount, all full by default.
    struct AudioOptions
    {
        int master = OptionStepCount;
        int music = OptionStepCount;
        int effects = OptionStepCount;
        int monsters = OptionStepCount;
        int voice = OptionStepCount;
        int ambient = OptionStepCount;
        // Not "interface": the headers of Windows make that word a keyword.
        int interfaceSounds = OptionStepCount;

        bool operator==(const AudioOptions&) const = default;
    };

    // What the wheel of the mouse does: nothing, or changes the weapon (turned up: the next one, or the previous one).
    enum class WheelMode
    {
        Off,
        NextPrevious,
        PreviousNext,
    };

    // The options of the MOUSE tab of the Controls page (see ControlOptionRows).
    struct MouseOptions
    {
        // Steps of OptionStepCount; the middle (5) is the turning speed of the game (see GetSensitivityScale).
        int sensitivity = OptionStepCount / 2;
        bool isYInverted = false;
        bool isSmoothed = false;
        WheelMode wheel = WheelMode::NextPrevious;

        bool operator==(const MouseOptions&) const = default;
    };

    // The options of the GAMEPAD tab of the Controls page (see ControlOptionRows).
    struct GamepadOptions
    {
        // Steps of OptionStepCount; the middle (5) is the turning speed of the game, as for the mouse.
        int sensitivity = OptionStepCount / 2;
        bool isYInverted = false;
        // Steps of 5% of the way of a stick (see GetStickDeadZone).
        int deadZone = 4;
        bool isAimAssistEnabled = true;
        // Steps of a tenth of the full strength; 0 is off.
        int vibration = OptionStepCount;
        bool areSticksSwapped = false;

        bool operator==(const GamepadOptions&) const = default;
    };

    // A key or a button of the mouse bound to an action, or nothing (monostate). A key is its place on the keyboard (the
    // scancode), whatever letter the layout puts there.
    using BoundInput = std::variant<std::monostate, Input::Key, Input::MouseButton>;

    // The actions the player can bind, in the order of the KEY BINDINGS tab; each has a primary and an alternate input.
    inline constexpr std::array<Input::Action, 11> RebindableActions = {
        Input::Action::MoveForward,     Input::Action::MoveBackward,  Input::Action::MoveLeft, Input::Action::MoveRight,
        Input::Action::Jump,            Input::Action::Fire,          Input::Action::ToggleFlashlight,
        Input::Action::OpenWeaponWheel, Input::Action::SelectWeapon1, Input::Action::SelectWeapon2,
        Input::Action::OpenLetters};
    inline constexpr int RebindableActionCount = static_cast<int>(RebindableActions.size());

    using KeyBindings = std::array<std::array<BoundInput, 2>, RebindableActions.size()>;

    // The keys the game comes with (see Input::InputBindings::CreateDefault): WASD, Space, the left button, F, Q, 1, 2, L;
    // no alternates.
    [[nodiscard]] KeyBindings GetDefaultKeyBindings();

    // The options of the Controls page.
    struct ControlsOptions
    {
        MouseOptions mouse;
        KeyBindings keys = GetDefaultKeyBindings();
        GamepadOptions gamepad;

        bool operator==(const ControlsOptions&) const = default;
    };

    // The colors the crosshair can have (see GetCrosshairColor).
    enum class CrosshairColor
    {
        White,
        Yellow,
        Green,
        Cyan,
    };

    // The options of the Gameplay page (see GameplayOptionRows): what moves the view and what the HUD shows.
    struct GameplayOptions
    {
        bool isScreenShakeEnabled = true;
        bool isWeaponSwayEnabled = true;
        bool isLandingDipEnabled = true;
        bool arePainEffectsEnabled = true;
        bool isHUDShown = true;
        bool isCrosshairShown = true;
        CrosshairColor crosshairColor = CrosshairColor::White;
        bool areHitMarkersShown = true;
        bool arePickupOutlinesShown = true;

        bool operator==(const GameplayOptions&) const = default;
    };

    // The language of the texts of the game. English for now; the others come with their translations.
    enum class Language
    {
        English,
    };

    inline constexpr int LanguageCount = 1;

    // Everything the player sets in the options menu, kept in Options.settings in their own folder (see
    // Platform::GetUserDataDirectory). The pages of the other sections come in their own steps.
    struct GameOptions
    {
        DisplayOptions display;
        GraphicsOptions graphics;
        AudioOptions audio;
        ControlsOptions controls;
        GameplayOptions gameplay;
        Language language = Language::English;
    };

    // The graphics options a game starts with: on a video card built into the processor without FSR 1.0 (stretched the
    // cheap way) and smoothed by TAA.
    [[nodiscard]] GraphicsOptions GetDefaultGraphicsOptions(bool isIntegratedGPU);

    // Binds every option to its name in the file ("display.window_mode = borderless").
    void BindGameOptions(Core::SettingsFile& file, GameOptions& options);

    // Brightness: how many stops the exposure moves, from -1 (step 0: half as bright) through 0 (the middle) to +1 (step
    // 10: twice as bright).
    [[nodiscard]] float GetBrightnessStops(int brightness);

    // A volume of steps of OptionStepCount as the loudness of a sound (0..1): the square of the share of the steps, so
    // every step sounds about as much quieter as the one before (the ear hears loudness on a logarithmic scale).
    [[nodiscard]] float GetVolume(int steps);

    // The vertical field of view (radians, what the camera takes) of a field of view across a 16:9 screen (degrees).
    [[nodiscard]] float CalculateVerticalFOV(int horizontalDegrees);

}
