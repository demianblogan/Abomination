#include "UI/OptionPictures.h"

#include <array>
#include <format>

namespace Abomination::UI
{
    namespace
    {
        // The pictures of one row: the beginning of the names of its images, the ends of them and the words under the
        // picture for every value, and which value the options have.
        struct PictureRow
        {
            std::string_view row;
            std::string_view image;
            std::span<const std::string_view> endings;
            std::span<const std::string_view> values;
            std::size_t (*choose)(const GameOptions& options);
        };

        constexpr std::array<std::string_view, 2> SwitchEndings = {"Off", "On"};
        constexpr std::array<std::string_view, 2> SwitchValues = {"OFF", "ON"};

        constexpr std::array<PictureRow, 1> PictureRows = {{
            {"CHROMATIC ABERRATION", "ChromaticAberration", SwitchEndings, SwitchValues,
             [](const GameOptions& options) -> std::size_t
             { return options.graphics.isChromaticAberrationEnabled ? 1 : 0; }},
        }};
    }

    std::optional<OptionPicture> FindOptionPicture(std::string_view rowName, const GameOptions& options)
    {
        for (const PictureRow& row : PictureRows)
        {
            if (row.row != rowName)
                continue;
            const std::size_t chosen = row.choose(options);
            return OptionPicture{.image = std::format("Images/Hints/{}{}.jpg", row.image, row.endings[chosen]),
                                 .values = row.values,
                                 .chosen = chosen};
        }
        return std::nullopt;
    }
}
