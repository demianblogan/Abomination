#include "UI/ControlOptionRows.h"

#include "Core/Files/SettingsFile.h"
#include "Input/InputBindings.h"

#include <gtest/gtest.h>

#include <algorithm>

namespace Abomination::UI
{
    namespace
    {
        constexpr int SensitivityRow = 0;
        constexpr int WheelRow = 3;
        constexpr int MoveForwardLine = 0;
        constexpr int JumpLine = 4;
        constexpr int FlashlightLine = 6;

        bool IsBound(const Input::InputBindings& bindings, Input::Action action, Input::InputBinding binding)
        {
            return std::ranges::find(bindings.GetBindings(action), binding) != bindings.GetBindings(action).end();
        }
    }

    TEST(ControlOptionRows, TheSensitivityIsABarInTheMiddle)
    {
        const MouseOptions options;
        const OptionRowView view = DescribeMouseRow(SensitivityRow, options);
        EXPECT_TRUE(view.isBar);
        EXPECT_EQ(view.filledSteps, 5);
        // The number beside the slider: how many times the speed of the game.
        EXPECT_EQ(view.text, "1.0");
        EXPECT_FLOAT_EQ(GetSensitivityScale(5), 1.0f);
        EXPECT_FLOAT_EQ(GetSensitivityScale(0), 0.25f);
        EXPECT_FLOAT_EQ(GetSensitivityScale(10), 4.0f);
    }

    TEST(ControlOptionRows, TheWheelGoesRound)
    {
        MouseOptions options;
        EXPECT_EQ(DescribeMouseRow(WheelRow, options).text, "NEXT / PREVIOUS");
        EXPECT_TRUE(ChangeMouseRow(WheelRow, 1, true, options));
        EXPECT_EQ(options.wheel, WheelMode::PreviousNext);
        EXPECT_FLOAT_EQ(GetWheelDirection(options.wheel), -1.0f);
        EXPECT_TRUE(ChangeMouseRow(WheelRow, 1, true, options));
        EXPECT_EQ(options.wheel, WheelMode::Off);
        EXPECT_FALSE(ChangeMouseRow(WheelRow, -1, false, options));
    }

    TEST(ControlOptionRows, TheFixedLinesComeAfterTheActions)
    {
        EXPECT_EQ(GetBindingLineName(JumpLine), "JUMP");
        EXPECT_FALSE(IsBindingLineFixed(JumpLine));
        EXPECT_TRUE(IsBindingLineFixed(RebindableActionCount));
        EXPECT_EQ(GetFixedLineKeys(RebindableActionCount), "ESC");
        EXPECT_EQ(GetFixedLineKeys(BindingLineCount - 1), "ALT + ENTER");
    }

    TEST(ControlOptionRows, AKeyTakenIsRefused)
    {
        const KeyBindings keys = GetDefaultKeyBindings();
        // F is the flashlight's: not for the jump, but the flashlight's own cell may have it again.
        EXPECT_EQ(FindInputOwner(JumpLine, 0, Input::Key::F, keys), "FLASHLIGHT");
        EXPECT_FALSE(FindInputOwner(FlashlightLine, 0, Input::Key::F, keys).has_value());
        EXPECT_EQ(FindInputOwner(JumpLine, 1, Input::Key::Escape, keys), "PAUSE / BACK");
        EXPECT_EQ(FindInputOwner(JumpLine, 1, Input::Key::F1, keys), "THE DEBUG TOOLS");
        EXPECT_FALSE(FindInputOwner(JumpLine, 1, Input::MouseButton::Back, keys).has_value());
    }

    TEST(ControlOptionRows, TheKeysOfThePlayerReplaceTheDefaultOnes)
    {
        KeyBindings keys = GetDefaultKeyBindings();
        EXPECT_TRUE(SetBoundInput(MoveForwardLine, 1, Input::Key::Up, keys));
        EXPECT_TRUE(SetBoundInput(JumpLine, 0, Input::MouseButton::Back, keys));
        EXPECT_FALSE(SetBoundInput(RebindableActionCount, 0, Input::Key::E, keys));

        Input::InputBindings bindings;
        ApplyKeyBindings(keys, bindings);
        EXPECT_TRUE(IsBound(bindings, Input::Action::MoveForward, Input::Key::W));
        EXPECT_TRUE(IsBound(bindings, Input::Action::MoveForward, Input::Key::Up));
        EXPECT_TRUE(IsBound(bindings, Input::Action::Jump, Input::MouseButton::Back));
        EXPECT_FALSE(IsBound(bindings, Input::Action::Jump, Input::Key::Space));
        // What the player does not bind stays, the buttons of the gamepad too.
        EXPECT_TRUE(IsBound(bindings, Input::Action::Jump, Input::GamepadButton::South));
        EXPECT_TRUE(IsBound(bindings, Input::Action::MoveForward, Input::StickDirection::LeftStickUp));
        EXPECT_TRUE(IsBound(bindings, Input::Action::ToggleScreenMode,
                            Input::KeyCombination{Input::Key::LeftAlt, Input::Key::Enter}));
    }

    TEST(ControlOptionRows, TheRowsOfTheGamepadHaveBarsAndSwitches)
    {
        GamepadOptions options;
        const auto textOf = [&options](GamepadRow row) { return DescribeGamepadRow(static_cast<int>(row), options).text; };
        EXPECT_EQ(textOf(GamepadRow::Sensitivity), "1.0");
        EXPECT_EQ(textOf(GamepadRow::InvertY), "OFF");
        EXPECT_EQ(textOf(GamepadRow::DeadZone), "20%");
        EXPECT_EQ(textOf(GamepadRow::AimAssist), "ON");
        EXPECT_EQ(textOf(GamepadRow::Vibration), "100%");
        EXPECT_EQ(textOf(GamepadRow::SwapSticks), "OFF");
        EXPECT_FLOAT_EQ(GetStickDeadZone(options.deadZone), 0.2f);
        EXPECT_FLOAT_EQ(GetVibrationScale(0), 0.0f);

        // A bar stops at its end, a switch goes round.
        constexpr int VibrationRow = static_cast<int>(GamepadRow::Vibration);
        EXPECT_FALSE(ChangeGamepadRow(VibrationRow, 1, true, options));
        EXPECT_TRUE(SetGamepadRowSteps(VibrationRow, 3, options));
        EXPECT_EQ(textOf(GamepadRow::Vibration), "30%");
        constexpr int SwapRow = static_cast<int>(GamepadRow::SwapSticks);
        EXPECT_TRUE(ChangeGamepadRow(SwapRow, 1, true, options));
        EXPECT_TRUE(options.areSticksSwapped);
        EXPECT_FALSE(SetGamepadRowSteps(SwapRow, 3, options));
    }

    TEST(ControlOptionRows, EveryTabHasItsRows)
    {
        ControlsOptions options;
        EXPECT_EQ(GetControlsRowCount(ControlsTab::KeyBindings), 0);
        EXPECT_FALSE(ChangeControlsRow(ControlsTab::KeyBindings, 1, 1, true, options));
        EXPECT_TRUE(ChangeControlsRow(ControlsTab::Gamepad, 1, 1, true, options));
        EXPECT_TRUE(options.gamepad.isYInverted);
        EXPECT_FALSE(options.mouse.isYInverted);
        EXPECT_EQ(GetControlsRowHint(ControlsTab::Gamepad, 2).title, "DEAD ZONE");
        EXPECT_EQ(GetControlsRowHint(ControlsTab::Mouse, 2).title, "SMOOTHING");
    }

    TEST(ControlOptionRows, AreWrittenAndReadBack)
    {
        GameOptions written;
        written.controls.mouse = {.sensitivity = 7, .isYInverted = true, .isSmoothed = true, .wheel = WheelMode::Off};
        written.controls.gamepad = {.sensitivity = 8, .isYInverted = true, .deadZone = 2, .isAimAssistEnabled = false,
                                    .vibration = 0, .areSticksSwapped = true};
        SetBoundInput(JumpLine, 1, Input::MouseButton::Forward, written.controls.keys);
        SetBoundInput(MoveForwardLine, 0, std::monostate(), written.controls.keys);
        Core::SettingsFile writer;
        BindGameOptions(writer, written);
        const std::string text = writer.Write();

        GameOptions read;
        Core::SettingsFile reader;
        BindGameOptions(reader, read);
        ASSERT_TRUE(reader.Read(text).has_value());
        EXPECT_EQ(read.controls, written.controls);
        EXPECT_FALSE(reader.Read("keys.jump = key nine").has_value());
    }
}
