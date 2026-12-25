#include "Application/LaunchOptions.h"

#include <algorithm>
#include <charconv>
#include <ranges>
#include <system_error>

namespace Abomination
{
    namespace
    {
        // Four or five numbers separated by commas (the fifth 0 when left out); nothing for anything else.
        std::optional<std::array<double, 5>> ParseStartNumbers(std::string_view text)
        {
            std::array<double, 5> numbers{};
            const char* position = text.data();
            const char* end = text.data() + text.size();
            for (std::size_t index = 0; index < numbers.size(); ++index)
            {
                const std::from_chars_result result = std::from_chars(position, end, numbers[index]);
                if (result.ec != std::errc{})
                    return std::nullopt;
                position = result.ptr;
                // The end after the fourth or the fifth number, else a comma before the next one.
                if (position == end)
                    return index >= 3 ? std::optional(numbers) : std::nullopt;
                if (*position != ',' || index + 1 == numbers.size())
                    return std::nullopt;
                ++position;
            }
            return std::nullopt;
        }
    }

    namespace
    {
        // The whole number text is, at most maximum; 0 if it is not a number.
        int ParseCount(std::string_view text, int maximum)
        {
            int count = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), count);
            return error == std::errc{} && end == text.data() + text.size() ? std::clamp(count, 0, maximum) : 0;
        }
    }

    namespace
    {
        // The keys between the commas; empty ones (",," or a comma at the end) are left out.
        std::vector<std::string> SplitKeys(std::string_view text)
        {
            std::vector<std::string> keys;
            for (const auto key : std::views::split(text, ','))
                if (!key.empty())
                    keys.emplace_back(std::string_view(key));
            return keys;
        }
    }

    LaunchOptions ParseLaunchOptions(std::span<const std::string_view> arguments)
    {
        LaunchOptions options;
        for (const std::string_view argument : arguments)
        {
            if (argument == "--benchmark")
                options.isBenchmark = true;
            else if (argument == "--route")
                options.isRoute = true;
            else if (argument == "--bake")
                options.isBake = true;
            else if (argument == "--bake=draft")
                options.isBake = options.isBakeDraft = true;
            else if (argument == "--screenshot")
                options.isScreenshot = true;
            else if (constexpr std::string_view Record = "--record="; argument.starts_with(Record) &&
                                                                       ParseCount(argument.substr(Record.size()),
                                                                                  LongestRecording) > 0)
                options.recordedSeconds = ParseCount(argument.substr(Record.size()), LongestRecording);
            else if (constexpr std::string_view Dogs = "--dogs="; argument.starts_with(Dogs) &&
                                                                   ParseCount(argument.substr(Dogs.size()), LargestPack) > 0)
                options.packSize = ParseCount(argument.substr(Dogs.size()), LargestPack);
            else if (argument == "--flashlight")
                options.isFlashlightOn = true;
            else if (argument == "--sweep")
                options.isSweep = true;
            else if (constexpr std::string_view Sweep = "--sweep="; argument.starts_with(Sweep))
            {
                options.isSweep = true;
                options.sweepSteps = SplitKeys(argument.substr(Sweep.size()));
            }
            else if (argument == "--hint-pictures")
                options.isHintPictures = true;
            else if (constexpr std::string_view Hints = "--hint-pictures="; argument.starts_with(Hints))
            {
                options.isHintPictures = true;
                options.hintScenes = SplitKeys(argument.substr(Hints.size()));
            }
            else if (constexpr std::string_view Start = "--start="; argument.starts_with(Start) &&
                                                                     ParseStartNumbers(argument.substr(Start.size())))
                options.startPlace = ParseStartNumbers(argument.substr(Start.size()));
            else if (constexpr std::string_view Map = "--map="; argument.starts_with(Map) && argument.size() > Map.size())
                options.mapPath = argument.substr(Map.size());
            else
                options.unknownArguments.emplace_back(argument);
        }

        return options;
    }

    bool StartsInLevel(const LaunchOptions& options)
    {
        return options.isBenchmark || options.packSize > 0 || options.isRoute || options.isSweep || options.isBake ||
               options.isHintPictures || options.startPlace.has_value() || !options.mapPath.empty();
    }
}
