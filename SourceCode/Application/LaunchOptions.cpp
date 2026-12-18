#include "Application/LaunchOptions.h"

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
            else if (argument == "--flashlight")
                options.isFlashlightOn = true;
            else if (argument == "--sweep")
                options.isSweep = true;
            else if (constexpr std::string_view Sweep = "--sweep="; argument.starts_with(Sweep))
            {
                // The keys between the commas; empty ones (",," or a comma at the end) are left out.
                options.isSweep = true;
                for (const auto key : std::views::split(argument.substr(Sweep.size()), ','))
                    if (!key.empty())
                        options.sweepSteps.emplace_back(std::string_view(key));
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
        return options.isBenchmark || options.isRoute || options.isSweep || options.isBake || options.startPlace.has_value() ||
               !options.mapPath.empty();
    }
}
