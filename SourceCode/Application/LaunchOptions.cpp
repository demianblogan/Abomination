#include "Application/LaunchOptions.h"

#include <charconv>
#include <ranges>
#include <system_error>

namespace Abomination
{
    namespace
    {
        // Four numbers separated by commas ("384,-1280,-24,90"), or nothing.
        std::optional<std::array<double, 4>> ParseFourNumbers(std::string_view text)
        {
            std::array<double, 4> numbers{};
            const char* position = text.data();
            const char* end = text.data() + text.size();
            for (std::size_t index = 0; index < numbers.size(); ++index)
            {
                const std::from_chars_result result = std::from_chars(position, end, numbers[index]);
                if (result.ec != std::errc{})
                    return std::nullopt;
                position = result.ptr;
                // A comma between the numbers, the end after the last one.
                const bool isLast = index + 1 == numbers.size();
                if (isLast ? position != end : (position == end || *position != ','))
                    return std::nullopt;
                if (!isLast)
                    ++position;
            }
            return numbers;
        }
    }

    LaunchOptions ParseLaunchOptions(std::span<const std::string_view> arguments)
    {
        LaunchOptions options;
        for (const std::string_view argument : arguments)
        {
            if (argument == "--benchmark")
                options.isBenchmark = true;
            else if (argument == "--bake")
                options.isBake = true;
            else if (argument == "--bake=draft")
                options.isBake = options.isBakeDraft = true;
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
                                                                     ParseFourNumbers(argument.substr(Start.size())))
                options.startPlace = ParseFourNumbers(argument.substr(Start.size()));
            else
                options.unknownArguments.emplace_back(argument);
        }

        return options;
    }
}
