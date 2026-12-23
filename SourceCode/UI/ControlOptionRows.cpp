#include "UI/ControlOptionRows.h"

#include "Input/InputBindings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        enum MouseRow
        {
            SensitivityRow,
            InvertYRow,
            SmoothingRow,
            WheelRow,
        };

        constexpr std::array<std::string_view, 3> WheelTexts = {"OFF", "NEXT / PREVIOUS", "PREVIOUS / NEXT"};

        constexpr std::array<OptionHint, MouseRowCount> MouseHints = {{
            {"SENSITIVITY", "How far the view turns as the mouse moves."},
            {"INVERT Y", "The mouse pushed forward looks down, as the stick of a plane."},
            {"SMOOTHING", "Evens out the movement of the mouse over two frames: softer, a little slower to answer."},
            {"WHEEL", "Changes the weapon with the wheel of the mouse: turned up, the next one or the previous one. The "
                      "buttons of the mouse are set in KEY BINDINGS."},
        }};

        struct LineText
        {
            std::string_view name;
            std::string_view hint;
        };

        // In the order of RebindableActions, then the fixed lines.
        constexpr std::array<LineText, BindingLineCount> Lines = {{
            {"MOVE FORWARD", "Walk ahead."},
            {"MOVE BACKWARD", "Step back."},
            {"MOVE LEFT", "Step to the left."},
            {"MOVE RIGHT", "Step to the right."},
            {"JUMP", "Jump."},
            {"ATTACK", "Swing the axe or fire the weapon in the hands."},
            {"FLASHLIGHT", "The flashlight on or off."},
            {"WEAPON WHEEL", "Held: the wheel of the weapons, the time slowed down. Released: the weapon under the mouse."},
            {"AXE", "The axe in the hands."},
            {"SHOTGUN", "The shotgun in the hands."},
            {"PAUSE / BACK", "The pause in a level; a page back in the menus."},
            {"CONFIRM", "Presses the selected item of a menu."},
            {"MENU NAVIGATION", "Moves through the items of a menu."},
            {"SCREEN MODE", "A window or the whole screen, at once."},
        }};

        constexpr std::array<std::string_view, FixedLineCount> FixedKeys = {"ESC", "ENTER", "ARROWS", "ALT + ENTER"};

        // The keys kept for the game itself: whose they are.
        std::optional<std::string_view> FindReservedOwner(const BoundInput& input)
        {
            const Input::Key* key = std::get_if<Input::Key>(&input);
            if (key == nullptr)
                return std::nullopt;
            switch (*key)
            {
                case Input::Key::Escape:
                    return Lines[RebindableActionCount].name;
                case Input::Key::Enter:
                case Input::Key::KeypadEnter:
                    return Lines[RebindableActionCount + 1].name;
                case Input::Key::F1:
                case Input::Key::F2:
                case Input::Key::F3:
                case Input::Key::Grave:
                    return "THE DEBUG TOOLS";
                default:
                    return std::nullopt;
            }
        }

        int Step(int value, int step, int count, bool wraps)
        {
            if (wraps)
                return ((value + step) % count + count) % count;
            return std::clamp(value + step, 0, count - 1);
        }

        OptionRowView Carousel(std::string_view text, int index, int count)
        {
            return {.text = std::string(text), .canDecrease = index > 0, .canIncrease = index < count - 1};
        }

        bool IsCell(int line, int column)
        {
            return line >= 0 && line < RebindableActionCount && (column == 0 || column == 1);
        }
    }

    OptionRowView DescribeMouseRow(int row, const MouseOptions& options)
    {
        switch (row)
        {
            case SensitivityRow:
            {
                // The number is how many times the speed of the game the view turns (see GetMouseSensitivityScale):
                // 1.0 in the middle, 0.3 to 4.0 at the ends.
                const int steps = std::clamp(options.sensitivity, 0, OptionStepCount);
                return {.text = std::format("{:.1f}", GetMouseSensitivityScale(steps)), .isBar = true,
                        .filledSteps = steps, .canDecrease = steps > 0, .canIncrease = steps < OptionStepCount};
            }
            case InvertYRow:
                return Carousel(options.isYInverted ? "ON" : "OFF", options.isYInverted ? 1 : 0, 2);
            case SmoothingRow:
                return Carousel(options.isSmoothed ? "ON" : "OFF", options.isSmoothed ? 1 : 0, 2);
            case WheelRow:
            {
                const auto index = static_cast<int>(options.wheel);
                return Carousel(WheelTexts[static_cast<std::size_t>(index)], index, 3);
            }
            default:
                return {};
        }
    }

    bool ChangeMouseRow(int row, int step, bool wraps, MouseOptions& options)
    {
        const MouseOptions old = options;
        switch (row)
        {
            case SensitivityRow:
                options.sensitivity = Step(options.sensitivity, step, OptionStepCount + 1, false);
                break;
            case InvertYRow:
                options.isYInverted = Step(options.isYInverted ? 1 : 0, step, 2, wraps) == 1;
                break;
            case SmoothingRow:
                options.isSmoothed = Step(options.isSmoothed ? 1 : 0, step, 2, wraps) == 1;
                break;
            case WheelRow:
                options.wheel = static_cast<WheelMode>(Step(static_cast<int>(options.wheel), step, 3, wraps));
                break;
            default:
                break;
        }
        return options != old;
    }

    bool SetMouseRowSteps(int row, int steps, MouseOptions& options)
    {
        if (row != SensitivityRow)
            return false;
        const int clamped = std::clamp(steps, 0, OptionStepCount);
        return std::exchange(options.sensitivity, clamped) != clamped;
    }

    OptionHint GetMouseRowHint(int row)
    {
        return row >= 0 && row < MouseRowCount ? MouseHints[static_cast<std::size_t>(row)] : OptionHint{};
    }

    bool IsBindingLineFixed(int line)
    {
        return line >= RebindableActionCount && line < BindingLineCount;
    }

    std::string_view GetBindingLineName(int line)
    {
        return line >= 0 && line < BindingLineCount ? Lines[static_cast<std::size_t>(line)].name : std::string_view();
    }

    OptionHint GetBindingLineHint(int line)
    {
        if (line < 0 || line >= BindingLineCount)
            return {};
        const LineText& text = Lines[static_cast<std::size_t>(line)];
        return {.title = text.name, .text = text.hint};
    }

    std::string_view GetFixedLineKeys(int line)
    {
        return IsBindingLineFixed(line) ? FixedKeys[static_cast<std::size_t>(line - RebindableActionCount)]
                                        : std::string_view();
    }

    BoundInput GetBoundInput(int line, int column, const KeyBindings& keys)
    {
        if (!IsCell(line, column))
            return {};
        return keys[static_cast<std::size_t>(line)][static_cast<std::size_t>(column)];
    }

    std::optional<std::string_view> FindInputOwner(int line, int column, const BoundInput& input, const KeyBindings& keys)
    {
        if (std::holds_alternative<std::monostate>(input))
            return std::nullopt;
        if (const std::optional<std::string_view> reserved = FindReservedOwner(input))
            return reserved;
        for (int other = 0; other < RebindableActionCount; ++other)
            for (int otherColumn = 0; otherColumn < 2; ++otherColumn)
                if ((other != line || otherColumn != column) && GetBoundInput(other, otherColumn, keys) == input)
                    return GetBindingLineName(other);
        return std::nullopt;
    }

    bool SetBoundInput(int line, int column, const BoundInput& input, KeyBindings& keys)
    {
        if (!IsCell(line, column))
            return false;
        BoundInput& cell = keys[static_cast<std::size_t>(line)][static_cast<std::size_t>(column)];
        return std::exchange(cell, input) != input;
    }

    float GetMouseSensitivityScale(int steps)
    {
        // 2 to the power of (steps - 5) / 2.5. Example: step 7 -> 2^0.8 = 1.74 times the speed of the game.
        const int clamped = std::clamp(steps, 0, OptionStepCount);
        return std::exp2(static_cast<float>(clamped - OptionStepCount / 2) / 2.5f);
    }

    float GetWheelDirection(WheelMode mode)
    {
        switch (mode)
        {
            case WheelMode::NextPrevious:
                return 1.0f;
            case WheelMode::PreviousNext:
                return -1.0f;
            default:
                return 0.0f;
        }
    }

    void ApplyKeyBindings(const KeyBindings& keys, Input::InputBindings& bindings)
    {
        bindings = Input::InputBindings::CreateDefault();
        for (std::size_t action = 0; action < RebindableActions.size(); ++action)
        {
            bindings.UnbindKeyboardAndMouse(RebindableActions[action]);
            for (const BoundInput& input : keys[action])
            {
                if (const Input::Key* key = std::get_if<Input::Key>(&input))
                    bindings.Bind(RebindableActions[action], *key);
                else if (const Input::MouseButton* button = std::get_if<Input::MouseButton>(&input))
                    bindings.Bind(RebindableActions[action], *button);
            }
        }
    }
}
