#pragma once

#include "UI/DisplayOptionRows.h"
#include "UI/GameOptions.h"

#include <glm/vec3.hpp>

#include <string_view>

namespace Abomination::UI
{
    // The tabs of the Gameplay page: VIEW (what moves the view and the weapon) and HUD (what is drawn over the picture).
    enum class GameplayTab
    {
        View,
        HUD,
    };

    inline constexpr int GameplayTabCount = 2;

    // The rows of a tab, from the top. VIEW: SCREEN SHAKE, WEAPON SWAY, LANDING DIP, PAIN EFFECTS; HUD: HUD, CROSSHAIR,
    // CROSSHAIR COLOR (grey without the crosshair), HIT MARKERS, ITEM OUTLINES. Like the rows of the other pages (see
    // DisplayOptionRows): kept apart from RmlUi, so they can be tested.
    inline constexpr int MaxGameplayRowCount = 5;

    [[nodiscard]] int GetGameplayRowCount(GameplayTab tab);

    [[nodiscard]] std::string_view GetGameplayRowName(GameplayTab tab, int row);
    [[nodiscard]] OptionRowView DescribeGameplayRow(GameplayTab tab, int row, const GameplayOptions& options);
    bool ChangeGameplayRow(GameplayTab tab, int row, int step, bool wraps, GameplayOptions& options);
    [[nodiscard]] OptionHint GetGameplayRowHint(GameplayTab tab, int row);

    // The color of the crosshair (linear 0..1, as the HUD writes it): white, or a light yellow, green or cyan that stand
    // out on the greenish grey stone of the levels.
    [[nodiscard]] glm::vec3 GetCrosshairColor(CrosshairColor color);
}
