#pragma once

#include "UI/DisplayOptionRows.h"
#include "UI/GameOptions.h"

namespace Abomination::UI
{
    // The row of the Language page: LANGUAGE, a carousel of the languages the game has (English for now; Spanish,
    // German, French, Russian and Ukrainian come with their translations). Like the rows of the other pages (see
    // DisplayOptionRows): kept apart from RmlUi, so it can be tested.
    inline constexpr int LanguageRowCount = 1;

    [[nodiscard]] OptionRowView DescribeLanguageRow(int row, const GameOptions& options);
    bool ChangeLanguageRow(int row, int step, bool wraps, GameOptions& options);
    [[nodiscard]] OptionHint GetLanguageRowHint(int row);
}
