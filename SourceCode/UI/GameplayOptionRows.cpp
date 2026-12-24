#include "UI/GameplayOptionRows.h"

#include <algorithm>
#include <array>
#include <string>

namespace Abomination::UI
{
    namespace
    {
        constexpr int CrosshairColorRow = 2;

        constexpr std::array<std::array<std::string_view, MaxGameplayRowCount>, GameplayTabCount> RowNames = {{
            {"SCREEN SHAKE", "WEAPON SWAY", "LANDING DIP", "PAIN EFFECTS"},
            {"HUD", "CROSSHAIR", "CROSSHAIR COLOR", "HIT MARKERS", "ITEM OUTLINES"},
        }};

        constexpr std::array<std::array<std::string_view, MaxGameplayRowCount>, GameplayTabCount> Hints = {{
            {"The view jerks at shots and blows.",
             "The weapon in the hands sways as the player walks and turns, and breathes while they stand.",
             "The view dips a little when the player lands after a jump or a fall.",
             "When the player is hurt the edges of the screen redden and the colors split for a moment. The marks "
             "showing where a blow came from stay."},
            {"Health, armor and ammunition at the bottom of the screen. The crosshair has rows of its own.",
             "The circle and the dot in the middle of the screen; the circle is as wide as the spread of the weapon.",
             "The color of the crosshair, to see it well on any wall.",
             "Short lines at the crosshair when a blow of the axe hits, red dots where the pellets of a shot hit.",
             "A glowing line around what can be picked up: red for health, green for armor, orange for ammunition, yellow "
             "for weapons."},
        }};

        constexpr std::array<std::string_view, 4> ColorNames = {"WHITE", "YELLOW", "GREEN", "CYAN"};

        // The switch of a row that is on or off, by its tab and row.
        bool* FindSwitch(GameplayTab tab, int row, GameplayOptions& options)
        {
            if (tab == GameplayTab::View)
            {
                const std::array<bool*, MaxGameplayRowCount> switches = {
                    &options.isScreenShakeEnabled, &options.isWeaponSwayEnabled, &options.isLandingDipEnabled,
                    &options.arePainEffectsEnabled};
                return row >= 0 && row < GetGameplayRowCount(tab) ? switches[static_cast<std::size_t>(row)] : nullptr;
            }
            const std::array<bool*, MaxGameplayRowCount> switches = {&options.isHUDShown, &options.isCrosshairShown, nullptr,
                                                                     &options.areHitMarkersShown,
                                                                     &options.arePickupOutlinesShown};
            return row >= 0 && row < GetGameplayRowCount(tab) ? switches[static_cast<std::size_t>(row)] : nullptr;
        }

        int Step(int value, int step, int count, bool wraps)
        {
            if (wraps)
                return ((value + step) % count + count) % count;
            return std::clamp(value + step, 0, count - 1);
        }
    }

    int GetGameplayRowCount(GameplayTab tab)
    {
        return tab == GameplayTab::HUD ? 5 : 4;
    }

    std::string_view GetGameplayRowName(GameplayTab tab, int row)
    {
        if (row < 0 || row >= GetGameplayRowCount(tab))
            return {};
        return RowNames[static_cast<std::size_t>(tab)][static_cast<std::size_t>(row)];
    }

    OptionRowView DescribeGameplayRow(GameplayTab tab, int row, const GameplayOptions& options)
    {
        // FindSwitch gives pointers to change the options: a copy is read here.
        GameplayOptions copy = options;
        if (tab == GameplayTab::HUD && row == CrosshairColorRow)
        {
            const auto index = static_cast<int>(options.crosshairColor);
            return {.text = std::string(ColorNames[static_cast<std::size_t>(index)]),
                    .canDecrease = index > 0,
                    .canIncrease = index < static_cast<int>(ColorNames.size()) - 1,
                    .isDisabled = !options.isCrosshairShown};
        }
        const bool* value = FindSwitch(tab, row, copy);
        if (value == nullptr)
            return {};
        return {.text = *value ? "ON" : "OFF", .canDecrease = *value, .canIncrease = !*value};
    }

    bool ChangeGameplayRow(GameplayTab tab, int row, int step, bool wraps, GameplayOptions& options)
    {
        const GameplayOptions old = options;
        if (tab == GameplayTab::HUD && row == CrosshairColorRow)
        {
            // The color of a crosshair not shown stays as it is.
            if (options.isCrosshairShown)
                options.crosshairColor = static_cast<CrosshairColor>(
                    Step(static_cast<int>(options.crosshairColor), step, static_cast<int>(ColorNames.size()), wraps));
        }
        else if (bool* value = FindSwitch(tab, row, options))
            *value = Step(*value ? 1 : 0, step, 2, wraps) == 1;
        return options != old;
    }

    OptionHint GetGameplayRowHint(GameplayTab tab, int row)
    {
        if (row < 0 || row >= GetGameplayRowCount(tab))
            return {};
        const auto tabIndex = static_cast<std::size_t>(tab);
        const auto rowIndex = static_cast<std::size_t>(row);
        return {.title = RowNames[tabIndex][rowIndex], .text = Hints[tabIndex][rowIndex]};
    }

    glm::vec3 GetCrosshairColor(CrosshairColor color)
    {
        switch (color)
        {
            case CrosshairColor::Yellow:
                return {0.95f, 0.84f, 0.35f};
            case CrosshairColor::Green:
                return {0.50f, 0.88f, 0.48f};
            case CrosshairColor::Cyan:
                return {0.44f, 0.85f, 0.91f};
            default:
                return {1.0f, 1.0f, 1.0f};
        }
    }
}
