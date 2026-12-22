#include "Audio/SoundTuning.h"

#include <charconv>
#include <format>

namespace Abomination::Audio
{
    namespace
    {
        // The files of the game have Windows line ends.
        constexpr std::string_view LineEnd = "\r\n";

        // The text without the spaces, tabs and line ends at its ends.
        std::string_view Trim(std::string_view text)
        {
            const std::size_t first = text.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos)
                return {};
            const std::size_t last = text.find_last_not_of(" \t\r\n");
            return text.substr(first, last - first + 1);
        }

        // Calls visit for every line of the text (without its line end), with its number from 1; stops when visit
        // returns false.
        template <typename Visit>
        void VisitLines(std::string_view text, Visit visit)
        {
            int number = 1;
            while (!text.empty())
            {
                const std::size_t lineEnd = text.find('\n');
                if (!visit(Trim(text.substr(0, lineEnd)), number))
                    return;
                text = lineEnd == std::string_view::npos ? std::string_view() : text.substr(lineEnd + 1);
                ++number;
            }
        }
    }

    std::expected<SoundTuning, std::string> ParseSoundTuning(std::string_view text)
    {
        SoundTuning tuning;
        std::string error;
        VisitLines(text, [&](std::string_view line, int number)
        {
            if (line.empty() || line.front() == '#')
                return true;

            const std::size_t equals = line.find('=');
            const std::string_view name = Trim(line.substr(0, equals));
            if (equals == std::string_view::npos || name.empty())
            {
                error = std::format("line {}: not \"name = volume\"", number);
                return false;
            }

            // from_chars reads the number exactly as written, whatever the language of the system (a point, never a comma).
            const std::string_view value = Trim(line.substr(equals + 1));
            float volume = 0.0f;
            const auto [end, result] = std::from_chars(value.data(), value.data() + value.size(), volume);
            if (value.empty() || result != std::errc() || end != value.data() + value.size() || volume < 0.0f)
            {
                error = std::format("line {}: no volume after the name", number);
                return false;
            }
            tuning.insert_or_assign(std::string(name), volume);
            return true;
        });

        if (!error.empty())
            return std::unexpected(error);
        return tuning;
    }

    std::string FormatSoundTuning(const SoundTuning& tuning, std::string_view oldText)
    {
        std::string text;
        VisitLines(oldText, [&](std::string_view line, int)
        {
            if (line.empty() || line.front() != '#')
                return false;
            text += line;
            text += LineEnd;
            return true;
        });

        // A map keeps its names sorted already.
        for (const auto& [name, volume] : tuning)
            text += std::format("{} = {:.2f}{}", name, volume, LineEnd);
        return text;
    }

    float FindTunedVolume(const SoundTuning& tuning, std::string_view name)
    {
        const auto found = tuning.find(name);
        return found != tuning.end() ? found->second : 1.0f;
    }
}
