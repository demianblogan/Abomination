#pragma once

#include "UI/GameOptions.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace Abomination::UI
{
    // The picture in the large letter of a hint: what the value chosen now looks like. The pictures of an option show the
    // same moment from the same place (see Application/HintPictures.h, which takes them), so going from value to value
    // only the option changes. Under the picture stand all its values, the chosen one marked: they say that there is more
    // to compare.
    struct OptionPicture
    {
        // The image, relative to the folder of the interface ("Images/Hints/ChromaticAberrationOn.jpg").
        std::string image;
        // The values with a picture, in the order of the row, and which of them is chosen.
        std::span<const std::string_view> values;
        std::size_t chosen = 0;
    };

    // The picture of a row by its name ("CHROMATIC ABERRATION", see OptionHint::title); nothing for a row without one:
    // its letter stays small.
    [[nodiscard]] std::optional<OptionPicture> FindOptionPicture(std::string_view rowName, const GameOptions& options);
}
