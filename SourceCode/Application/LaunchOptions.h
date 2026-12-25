#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Abomination
{
    // What the command line asks the game to do: "Abomination.exe --benchmark".
    struct LaunchOptions
    {
        // --benchmark: a repeatable scene for the profiler (see Tools/Profiling/Capture.ps1): the start map, nobody at the
        // controls, an invulnerable player the dogs attack, a screenshot halfway, and the game closes itself after
        // BenchmarkDuration.
        bool isBenchmark = false;

        // --route: the benchmark route (see Application/BenchmarkRoute.h): the player walks through the level by themself
        // (no dogs, nobody at the controls), the frames of every part of the way are measured, the report is written next
        // to the executable (RouteReportFileName) and the game closes. Starts at the info_player_start of the map.
        bool isRoute = false;

        // --bake: bakes the lightmap of the start map at the final quality as soon as the level is loaded, saves it as a
        // bake started from the Lighting window does (see Application::UpdateLightmapBake), and closes the game. For a
        // long bake that nobody has to start or wait for by hand.
        bool isBake = false;

        // --bake=draft: the same at the draft quality (see Baking::BakeQuality), in a minute or two: to measure the baker.
        bool isBakeDraft = false;

        // --flashlight: the flashlight of the player shines from the first frame. With --benchmark it measures what the
        // light costs (Tools/Profiling/Capture.ps1 -Flashlight).
        bool isFlashlightOn = false;

        // --dogs=5: a pack of so many dogs (at most LargestPack) in front of the player as the level starts: with --benchmark
        // it measures what a fight costs. 0: only the monsters of the map.
        int packSize = 0;

        // --sweep: the render sweep (see Application/RenderSweep.h): the view stands still at the start of the map (or at
        // --start), the renderer turns its features off one at a time, and the game writes what each costs and closes.
        // --sweep=ao,fog measures only the steps of these keys (see RenderSweepStep::key); sweepSteps holds them.
        bool isSweep = false;
        std::vector<std::string> sweepSteps;

        // --start=x,y,z,angle[,pitch]: the player starts here instead of at the info_player_start of the map, in map units
        // and degrees like an entity in TrenchBroom (z of its origin, angle of its facing), looking up by pitch degrees
        // (down below 0; 0 when left out). For measuring one place again and again with --benchmark (the stairs of the
        // chapel, its nave), or looking at the sun. An argument that is not four or five numbers is unknown.
        std::optional<std::array<double, 5>> startPlace;

        // --screenshot: the game opens as usual, and after ScreenshotDelay seconds on the main menu it saves the picture of
        // the scene behind the menu (without the menu and the title: ScreenshotFileName next to the executable) and closes.
        // For pictures of the scene: to try things over it, for the README. With --start the picture of the level from there.
        bool isScreenshot = false;

        // --record=8: like --screenshot, but a picture of every frame of so many seconds (at most LongestRecording), as frames
        // of a film of RecordingFrameRate, into the folder RecordingDirectoryName next to the executable. The time of the
        // game goes by frame by frame, however long saving one takes, so the film runs smoothly (see
        // Tools/Recording/Record.ps1, which makes it). 0: nothing recorded.
        int recordedSeconds = 0;

        // --hint-pictures: takes the pictures of the hints of the options (see Application/HintPictures.h) into the folder
        // HintPictureDirectoryName next to the executable, and closes the game; Tools/HintPictures/Take.ps1 runs it.
        // --hint-pictures=chromatic-aberration takes only the scenes of these keys; hintScenes holds them. With --start all
        // of them from there, the whole screen: to look for a place for a scene.
        bool isHintPictures = false;
        std::vector<std::string> hintScenes;

        // --map=Maps/MainMenu.map: the game goes straight into this map (relative to the assets folder) instead of the
        // start map; with --bake, bakes its light (the scene of the main menu has its own lightmap). Empty without it.
        std::string mapPath;

        // Not from the command line: the Assets folder of the repository this executable was built from, when it is still
        // there (set by main(), empty on any other computer). A lightmap baked by a Release build is saved there too, so
        // the fast Release bake reaches the Debug build and the repository (see Application::UpdateLightmapBake).
        std::filesystem::path projectAssetsDirectory;

        // Arguments the game does not know, kept so that main() can write them to the log.
        std::vector<std::string> unknownArguments;
    };

    // How long a benchmark runs, in seconds of game time.
    constexpr int BenchmarkDuration = 20;

    // --dogs: the most dogs it places.
    constexpr int LargestPack = 20;

    // --screenshot: how long the menu is seen before its scene is saved, and the file (next to the executable).
    constexpr float ScreenshotDelay = 3.0f;
    constexpr std::string_view ScreenshotFileName = "MenuScene.png";

    // --record: frames per second of the film, how long it may get (seconds), and the folder of its frames.
    constexpr int RecordingFrameRate = 30;
    constexpr int LongestRecording = 60;
    constexpr std::string_view RecordingDirectoryName = "Recording";

    // The frame the benchmark saves halfway, next to the executable (Tools/Profiling/Capture.ps1 keeps it with the capture).
    constexpr std::string_view BenchmarkScreenshotFileName = "Benchmark.png";

    // arguments: the command line without the name of the executable (argv[1] ... argv[argc - 1]).
    [[nodiscard]] LaunchOptions ParseLaunchOptions(std::span<const std::string_view> arguments);

    // Whether the game goes straight into the level, past the main menu: the benchmark, the route, the sweep, a bake, a
    // start place and a map are run for measuring or by hand, again and again, and need nobody to press New Game.
    [[nodiscard]] bool StartsInLevel(const LaunchOptions& options);
}
