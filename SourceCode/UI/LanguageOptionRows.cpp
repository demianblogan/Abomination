#include "UI/LanguageOptionRows.h"

#include <algorithm>
#include <array>
#include <string>

namespace Abomination::UI
{
    namespace
    {
        // The names of the languages, each in its own language, in the order of Language.
        constexpr std::array<std::string_view, LanguageCount> LanguageNames = {"ENGLISH"};
    }

    OptionRowView DescribeLanguageRow(int row, const GameOptions& options)
    {
        if (row != 0)
            return {};
        const auto index = static_cast<int>(options.language);
        return {.text = std::string(LanguageNames[static_cast<std::size_t>(index)]),
                .canDecrease = index > 0,
                .canIncrease = index < LanguageCount - 1};
    }

    bool ChangeLanguageRow(int row, int step, bool wraps, GameOptions& options)
    {
        if (row != 0)
            return false;
        const int index = static_cast<int>(options.language);
        const int next = wraps ? ((index + step) % LanguageCount + LanguageCount) % LanguageCount
                               : std::clamp(index + step, 0, LanguageCount - 1);
        options.language = static_cast<Language>(next);
        return next != index;
    }

    OptionHint GetLanguageRowHint(int row)
    {
        if (row != 0)
            return {};
        return {"LANGUAGE", "The language of the menus, the HUD and the texts of the game. More languages come later."};
    }
}
