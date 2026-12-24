#include "UI/GamepadLetter.h"

#include "UI/ControlOptionRows.h"

#include <gtest/gtest.h>

namespace Abomination::UI
{
    using Input::GamepadButton;

    TEST(GamepadLetter, TheSensitivityIsAboutTheStickThatLooks)
    {
        constexpr int Row = static_cast<int>(GamepadRow::Sensitivity);
        GamepadOptions options;
        EXPECT_TRUE(IsGamepadPartOfRow(GamepadButton::RightStick, Row, options));
        EXPECT_FALSE(IsGamepadPartOfRow(GamepadButton::LeftStick, Row, options));

        options.areSticksSwapped = true;
        EXPECT_FALSE(IsGamepadPartOfRow(GamepadButton::RightStick, Row, options));
        EXPECT_TRUE(IsGamepadPartOfRow(GamepadButton::LeftStick, Row, options));
    }

    TEST(GamepadLetter, TheAimAssistIsAboutTheTriggerToo)
    {
        constexpr int Row = static_cast<int>(GamepadRow::AimAssist);
        EXPECT_TRUE(IsGamepadPartOfRow(GamepadButton::RightTrigger, Row, {}));
        EXPECT_TRUE(IsGamepadPartOfRow(GamepadButton::RightStick, Row, {}));
        EXPECT_FALSE(IsGamepadPartOfRow(GamepadButton::LeftStick, Row, {}));
    }

    TEST(GamepadLetter, WithoutARowNothingIsRed)
    {
        EXPECT_FALSE(IsGamepadPartOfRow(GamepadButton::RightStick, -1, {}));
        EXPECT_FALSE(IsGamepadPartOfRow(GamepadButton::RightStick, GamepadRowCount, {}));
    }
}
