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
        EXPECT_FLOAT_EQ(GetMouseSensitivityScale(5), 1.0f);
        EXPECT_FLOAT_EQ(GetMouseSensitivityScale(0), 0.25f);
        EXPECT_FLOAT_EQ(GetMouseSensitivityScale(10), 4.0f);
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

    TEST(ControlOptionRows, AreWrittenAndReadBack)
    {
        GameOptions written;
        written.controls.mouse = {.sensitivity = 7, .isYInverted = true, .isSmoothed = true, .wheel = WheelMode::Off};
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
