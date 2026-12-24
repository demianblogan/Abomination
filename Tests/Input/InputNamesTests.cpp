#include "Input/InputNames.h"

#include <gtest/gtest.h>

namespace Abomination::Input
{
    TEST(InputNames, FormatsEveryKindOfBinding)
    {
        EXPECT_EQ(FormatBinding(Key::W), "W");
        EXPECT_EQ(FormatBinding(KeyCombination{.modifier = Key::LeftAlt, .key = Key::Enter}), "Left Alt + Enter");
        EXPECT_EQ(FormatBinding(MouseButton::Right), "Right mouse button");
        EXPECT_EQ(FormatBinding(GamepadButton::LeftShoulder), "Gamepad LB");
        EXPECT_EQ(FormatBinding(StickDirection::LeftStickUp), "Left stick up");
    }

    // Every default binding has a real name, so the Controls window never shows "?".
    TEST(InputNames, EveryDefaultBindingHasAName)
    {
        const InputBindings bindings = InputBindings::CreateDefault();
        for (std::size_t index = 0; index < ActionCount; ++index)
        {
            const auto action = static_cast<Action>(index);
            EXPECT_FALSE(DescribeAction(action).name.empty());
            for (const InputBinding& binding : bindings.GetBindings(action))
                EXPECT_EQ(FormatBinding(binding).find('?'), std::string::npos) << DescribeAction(action).name;
        }
    }
}
