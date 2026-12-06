#pragma once

#include <filesystem>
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

        // --bake: bakes the lightmap of the start map at the final quality as soon as the level is loaded, saves it as a
        // bake started from the Renderer window does (see Application::UpdateLightmapBake), and closes the game. For a
        // long bake that nobody has to start or wait for by hand.
        bool isBake = false;

        // Not from the command line: the Assets folder of the repository this executable was built from, when it is still
        // there (set by main(), empty on any other computer). A lightmap baked by a Release build is saved there too, so
        // the fast Release bake reaches the Debug build and the repository (see Application::UpdateLightmapBake).
        std::filesystem::path projectAssetsDirectory;

        // Arguments the game does not know, kept so that main() can write them to the log.
        std::vector<std::string> unknownArguments;
    };

    // How long a benchmark runs, in seconds of game time.
    constexpr int BenchmarkDuration = 20;

    // The frame the benchmark saves halfway, next to the executable (Tools/Profiling/Capture.ps1 keeps it with the capture).
    constexpr std::string_view BenchmarkScreenshotFileName = "Benchmark.png";

    // arguments: the command line without the name of the executable (argv[1] ... argv[argc - 1]).
    [[nodiscard]] LaunchOptions ParseLaunchOptions(std::span<const std::string_view> arguments);
}
