#include "World/Episode.h"

#include "Core/Files/FileSystem.h"
#include "Core/Files/SettingsFile.h"

#include <algorithm>
#include <format>
#include <system_error>

namespace Abomination::World
{
    std::expected<Episode, std::string> ParseEpisode(std::string_view text)
    {
        Episode episode;
        Core::SettingsFile file;
        file.Bind("name", episode.name);
        file.Bind("story", episode.isInStory);
        file.Bind("color_grade", episode.colorGradePath);
        file.Bind("levels", episode.levelPaths);
        file.Bind("level_names", episode.levelNames);
        file.Bind("loading_bar", episode.loadingBarPath);
        file.Bind("letters", episode.letterPaths);
        if (const std::expected<void, std::string> read = file.Read(text); !read.has_value())
            return std::unexpected(read.error());

        if (episode.name.empty())
            return std::unexpected("no name");
        if (episode.levelPaths.empty())
            return std::unexpected("no levels");
        return episode;
    }

    std::vector<Episode> LoadEpisodes(const std::filesystem::path& folder, std::vector<std::string>& errors)
    {
        // The files first, sorted: a directory_iterator gives them in no particular order.
        std::vector<std::filesystem::path> paths;
        std::error_code error;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder, error))
            if (entry.is_regular_file() && entry.path().extension() == ".episode")
                paths.push_back(entry.path());
        if (error)
            errors.push_back(std::format("{}: {}", Core::ToUTF8String(folder), error.message()));
        std::ranges::sort(paths);

        std::vector<Episode> episodes;
        for (const std::filesystem::path& path : paths)
        {
            const std::expected<std::string, std::string> text = Core::ReadTextFile(path);
            if (!text.has_value())
            {
                errors.push_back(text.error());
                continue;
            }

            std::expected<Episode, std::string> episode = ParseEpisode(*text);
            if (!episode.has_value())
            {
                errors.push_back(std::format("{}: {}", Core::ToUTF8String(path.filename()), episode.error()));
                continue;
            }
            episodes.push_back(std::move(*episode));
        }
        return episodes;
    }

    std::string GetLevelName(std::string_view levelPath)
    {
        return Core::ToUTF8String(std::filesystem::path(levelPath).stem());
    }

    std::string GetLevelTitle(const Episode& episode, std::size_t level)
    {
        if (level < episode.levelNames.size() && !episode.levelNames[level].empty())
            return episode.levelNames[level];
        return GetLevelName(episode.levelPaths[level]);
    }
}
