#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Abomination::World
{
    // An episode: levels in the order they are played, under one mood. Described by a file in Assets/Episodes (see
    // Core::SettingsFile), so the map files know nothing of the episode they belong to:
    //
    //     name = Purgatory
    //     color_grade = ColorGrades/Episode1.grade
    //     levels = Maps/Chapel.map, Maps/Crypt.map
    //     level_names = Chapel, Crypt
    //     loading_bar = UI/Images/LoadingBarEpisode1.png
    //     letters = Letters/Episode1Level1.txt, Letters/Episode1Level2.txt
    struct Episode
    {
        // As the Levels menu shows it.
        std::string name;

        // The color grade of every level of the episode, relative to the assets; empty for none (the colors as the tone
        // mapping leaves them).
        std::string colorGradePath;

        // The maps, relative to the assets, in the order they are played.
        std::vector<std::string> levelPaths;

        // The names of the levels as the loading screen shows them, in the order of levelPaths. A level without one
        // (the list is shorter) is called by the name of its map (see GetLevelName).
        std::vector<std::string> levelNames;

        // The picture of the bars at the top and the bottom of the loading screen, relative to the assets: every episode
        // has its own (see Tools/Blender/MakeLoadingBars.py). Empty for none.
        std::string loadingBarPath;

        // The texts of the letters of the story, relative to the assets, in the order of levelPaths: one lies in every level.
        // A level past the end of the list has none.
        std::vector<std::string> letterPaths;
    };

    // Reads an episode from the text of its file. An episode without a name or without levels is an error.
    [[nodiscard]] std::expected<Episode, std::string> ParseEpisode(std::string_view text);

    // Every episode in the folder (Assets/Episodes/*.episode), in the order of the file names: Episode1, Episode2, ...
    // A file that cannot be read is left out; what is wrong with it goes into errors, one line per file.
    [[nodiscard]] std::vector<Episode> LoadEpisodes(const std::filesystem::path& folder, std::vector<std::string>& errors);

    // The name of a level as the Levels menu shows it: the name of its map file ("Maps/Chapel.map" -> "Chapel").
    [[nodiscard]] std::string GetLevelName(std::string_view levelPath);
}
