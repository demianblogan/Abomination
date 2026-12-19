#pragma once

#include "Platform/ScreenMode.h"
#include "Platform/VSyncMode.h"
#include "Platform/WindowSizing.h"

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

    // Three steps of quality: of the shadows that move and of the clouds (see GraphicsOptionRows).
    enum class GraphicsQuality
    {
        Low,
        Medium,
        High,
    };

    // How a picture drawn smaller than the screen is stretched over it: smoothly and then sharpened (the renderer's
    // Upscaling::Sharpened), or by FSR 1.0 (Upscaling::FSR). Plain bilinear is left to the console.
    enum class GraphicsUpscaling
    {
        Bilinear,
        FSR,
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
        bool isFXAAEnabled = true;

        // LIGHTING.
        GraphicsQuality shadows = GraphicsQuality::Medium;
        GraphicsQuality clouds = GraphicsQuality::High;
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
        bool isColorGradingEnabled = true;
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

    // Everything the player sets in the options menu, kept in Options.settings in their own folder (see
    // Platform::GetUserDataDirectory). The pages of the other sections come in their own steps.
    struct GameOptions
    {
        DisplayOptions display;
        GraphicsOptions graphics;
        AudioOptions audio;
    };

    // The graphics options a game starts with: on a video card built into the processor the world is drawn at 75% (and
    // stretched the cheap way) and the clouds are low.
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
