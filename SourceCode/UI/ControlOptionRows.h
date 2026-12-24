#pragma once

#include "UI/DisplayOptionRows.h"
#include "UI/GameOptions.h"

#include <optional>
#include <string_view>

namespace Abomination::Input
{
    class InputBindings;
}

namespace Abomination::UI
{
    // The tabs of the Controls page.
    enum class ControlsTab
    {
        Mouse,
        KeyBindings,
        Gamepad,
    };
    inline constexpr int ControlsTabCount = 3;

    // The rows of the MOUSE tab, from the top: SENSITIVITY (a bar), INVERT Y, SMOOTHING and WHEEL. Like the rows of the
    // other pages (see DisplayOptionRows): kept apart from RmlUi, so they can be tested.
    inline constexpr int MouseRowCount = 4;

    [[nodiscard]] OptionRowView DescribeMouseRow(int row, const MouseOptions& options);
    bool ChangeMouseRow(int row, int step, bool wraps, MouseOptions& options);
    bool SetMouseRowSteps(int row, int steps, MouseOptions& options);
    [[nodiscard]] OptionHint GetMouseRowHint(int row);

    // The rows of the GAMEPAD tab, from the top: SENSITIVITY, INVERT Y, DEAD ZONE, AIM ASSIST, VIBRATION, SWAP STICKS (the
    // sensitivity, the dead zone and the vibration are bars).
    enum class GamepadRow
    {
        Sensitivity,
        InvertY,
        DeadZone,
        AimAssist,
        Vibration,
        SwapSticks,
    };
    inline constexpr int GamepadRowCount = 6;

    [[nodiscard]] OptionRowView DescribeGamepadRow(int row, const GamepadOptions& options);
    bool ChangeGamepadRow(int row, int step, bool wraps, GamepadOptions& options);
    bool SetGamepadRowSteps(int row, int steps, GamepadOptions& options);
    [[nodiscard]] OptionHint GetGamepadRowHint(int row);

    // The rows of the tab shown, of the mouse or of the gamepad; KEY BINDINGS has lines instead of rows (none here). The
    // name of a row is the title of its hint.
    [[nodiscard]] int GetControlsRowCount(ControlsTab tab);
    [[nodiscard]] OptionRowView DescribeControlsRow(ControlsTab tab, int row, const ControlsOptions& options);
    bool ChangeControlsRow(ControlsTab tab, int row, int step, bool wraps, ControlsOptions& options);
    bool SetControlsRowSteps(ControlsTab tab, int row, int steps, ControlsOptions& options);
    [[nodiscard]] OptionHint GetControlsRowHint(ControlsTab tab, int row);

    // The lines of the KEY BINDINGS tab: an action each, with a primary and an alternate input (columns 0 and 1). First
    // the actions the player binds (RebindableActions), then those whose keys cannot be changed: PAUSE / BACK (Esc),
    // CONFIRM (Enter), MENU NAVIGATION (the arrows) and SCREEN MODE (Alt+Enter), grey under a rule.
    inline constexpr int FixedLineCount = 4;
    inline constexpr int BindingLineCount = RebindableActionCount + FixedLineCount;

    [[nodiscard]] bool IsBindingLineFixed(int line);
    [[nodiscard]] std::string_view GetBindingLineName(int line);
    [[nodiscard]] OptionHint GetBindingLineHint(int line);

    // The key of a line that cannot be changed, as it is written: "ESC", "ENTER", "ARROWS", "ALT + ENTER".
    [[nodiscard]] std::string_view GetFixedLineKeys(int line);

    // The input of a cell of a line the player binds (nothing for a fixed line).
    [[nodiscard]] BoundInput GetBoundInput(int line, int column, const KeyBindings& keys);

    // Who already has an input, if it is not this cell: another action (its name), CONFIRM or PAUSE / BACK (Enter, Esc),
    // or the debug tools (F1, F2, F3, `). The menu refuses such an input and says who has it.
    [[nodiscard]] std::optional<std::string_view> FindInputOwner(int line, int column, const BoundInput& input,
                                                                const KeyBindings& keys);

    // Puts an input into a cell, or empties it. Return whether the bindings changed.
    bool SetBoundInput(int line, int column, const BoundInput& input, KeyBindings& keys);

    // How much faster or slower than the game's own speed the view turns: twice as fast every 2.5 steps away from the
    // middle (step 0: a quarter, 5: as it is, 10: four times). The same for the mouse and for the stick.
    [[nodiscard]] float GetSensitivityScale(int steps);

    // How far a stick may stand off its middle before the game feels it, as a share of its way (0..0.5).
    [[nodiscard]] float GetStickDeadZone(int steps);

    // How strong the vibration of the gamepad is, 0 (off) to 1.
    [[nodiscard]] float GetVibrationScale(int steps);

    // What a notch of the wheel turned up does to the weapon: 1 the next one, -1 the previous one, 0 nothing.
    [[nodiscard]] float GetWheelDirection(WheelMode mode);

    // The bindings of the game with the player's keys in place of the default ones (the other bindings, Esc, Alt+Enter
    // and the debug keys, stay as Input::InputBindings::CreateDefault makes them).
    void ApplyKeyBindings(const KeyBindings& keys, Input::InputBindings& bindings);
}
