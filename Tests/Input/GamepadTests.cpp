#include "Input/ActionStates.h"
#include "Input/Gamepad.h"
#include "Input/InputBindings.h"
#include "Input/InputDevices.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

namespace Abomination::Input
{
    TEST(Gamepad, ButtonIsPressedForOneFrameAndHeldUntilReleased)
    {
        Gamepad gamepad;
        gamepad.PressButton(GamepadButton::South);
        EXPECT_TRUE(gamepad.WasButtonPressed(GamepadButton::South));
        EXPECT_TRUE(gamepad.WasAnyButtonPressed());

        gamepad.StartFrame();
        EXPECT_FALSE(gamepad.WasButtonPressed(GamepadButton::South));
        EXPECT_TRUE(gamepad.IsButtonHeld(GamepadButton::South));

        gamepad.ReleaseButton(GamepadButton::South);
        EXPECT_TRUE(gamepad.WasButtonReleased(GamepadButton::South));
        EXPECT_FALSE(gamepad.IsButtonHeld(GamepadButton::South));
    }

    TEST(Gamepad, UnknownButtonIsIgnored)
    {
        Gamepad gamepad;
        gamepad.PressButton(static_cast<GamepadButton>(25));
        EXPECT_FALSE(gamepad.WasAnyButtonPressed());
    }

    // A finger trembling around the point where the trigger is pressed does not press it again and again.
    TEST(Gamepad, TriggerIsLetGoLowerThanItIsPressed)
    {
        Gamepad gamepad;
        gamepad.SetTriggers(0.0f, 0.4f);
        EXPECT_TRUE(gamepad.WasButtonPressed(GamepadButton::RightTrigger));
        EXPECT_FALSE(gamepad.IsButtonHeld(GamepadButton::LeftTrigger));

        gamepad.StartFrame();
        gamepad.SetTriggers(0.0f, 0.3f);
        EXPECT_TRUE(gamepad.IsButtonHeld(GamepadButton::RightTrigger));
        gamepad.SetTriggers(0.0f, 0.1f);
        EXPECT_FALSE(gamepad.IsButtonHeld(GamepadButton::RightTrigger));
    }

    TEST(Gamepad, StickInDeadZoneIsStill)
    {
        EXPECT_EQ(ApplyStickDeadZone({0.1f, -0.1f}, 0.2f), glm::vec2(0.0f));
        EXPECT_EQ(ApplyStickDeadZone({0.0f, 0.0f}, 0.0f), glm::vec2(0.0f));
    }

    TEST(Gamepad, StickGrowsFromTheEdgeOfTheDeadZoneAndKeepsItsDirection)
    {
        EXPECT_NEAR(ApplyStickDeadZone({0.21f, 0.0f}, 0.2f).x, 0.0133f, 1e-3f);
        EXPECT_NEAR(ApplyStickDeadZone({0.0f, -0.575f}, 0.2f).y, -0.5f, 1e-4f);
        EXPECT_NEAR(glm::length(ApplyStickDeadZone({1.0f, 1.0f}, 0.2f)), 1.0f, 1e-5f);

        const glm::vec2 stick(0.5f, 0.25f);
        const glm::vec2 shaped = ApplyStickDeadZone(stick, 0.2f);
        EXPECT_NEAR(shaped.x / shaped.y, stick.x / stick.y, 1e-4f);
    }

    TEST(Gamepad, ReleaseAllLetsGoOfButtonsAndSticks)
    {
        Gamepad gamepad;
        gamepad.PressButton(GamepadButton::LeftShoulder);
        gamepad.SetSticks({1.0f, 0.0f}, {0.0f, 1.0f});
        gamepad.ReleaseAll();
        EXPECT_FALSE(gamepad.IsButtonHeld(GamepadButton::LeftShoulder));
        EXPECT_TRUE(gamepad.WasButtonReleased(GamepadButton::LeftShoulder));
        EXPECT_EQ(gamepad.GetLeftStick(), glm::vec2(0.0f));
        EXPECT_EQ(gamepad.GetRightStick(), glm::vec2(0.0f));
    }

    // The stick pushed a little gives a weak action, a key always a full one.
    TEST(Gamepad, StickMovesAsFarAsItIsPushed)
    {
        const InputBindings bindings = InputBindings::CreateDefault();
        InputDevices devices;
        ActionStates actions;

        // Up on the stick is negative (y points down) and walks forward.
        devices.gamepad.SetDeadZone(0.0f);
        devices.gamepad.SetSticks({0.0f, -0.475f}, {});
        actions.Update(devices, bindings);
        EXPECT_TRUE(actions.IsActionActive(Action::MoveForward));
        EXPECT_NEAR(actions.GetAxis(Action::MoveForward, Action::MoveBackward), 0.5f, 1e-4f);

        devices.keyboard.PressKey(Key::W);
        actions.Update(devices, bindings);
        EXPECT_FLOAT_EQ(actions.GetAxis(Action::MoveForward, Action::MoveBackward), 1.0f);
    }

    TEST(Gamepad, DefaultButtonsTriggerActions)
    {
        const InputBindings bindings = InputBindings::CreateDefault();
        InputDevices devices;
        ActionStates actions;
        devices.gamepad.PressButton(GamepadButton::South);
        devices.gamepad.SetTriggers(0.0f, 1.0f);
        actions.Update(devices, bindings);
        EXPECT_TRUE(actions.WasActionStarted(Action::Jump));
        EXPECT_TRUE(actions.WasActionStarted(Action::Fire));
        EXPECT_FALSE(actions.IsActionActive(Action::Pause));
    }

    TEST(Gamepad, SwappedSticksChangePlacesForTheWholeGame)
    {
        Gamepad gamepad;
        gamepad.SetSticksSwapped(true);
        gamepad.SetSticks({1.0f, 0.0f}, {0.0f, -1.0f});
        EXPECT_FLOAT_EQ(gamepad.GetRightStick().x, 1.0f);
        EXPECT_FLOAT_EQ(gamepad.GetLeftStick().y, -1.0f);
        // The player walks with the right one.
        EXPECT_FLOAT_EQ(gamepad.GetStrength(StickDirection::LeftStickUp), 1.0f);
        EXPECT_FLOAT_EQ(gamepad.GetStrength(StickDirection::LeftStickRight), 0.0f);
    }

    TEST(InputDevices, DeviceInUseIsTheOneTouchedLast)
    {
        InputDevices devices;
        UpdateDeviceInUse(devices);
        EXPECT_EQ(devices.deviceInUse, DeviceInUse::KeyboardAndMouse);

        devices.gamepad.PressButton(GamepadButton::East);
        UpdateDeviceInUse(devices);
        EXPECT_EQ(devices.deviceInUse, DeviceInUse::Gamepad);
        EXPECT_TRUE(WasAnyInputPressed(devices));

        // The table shakes: the mouse moves by a pixel.
        devices.gamepad.StartFrame();
        devices.mouse.Move({1.0f, 0.0f});
        UpdateDeviceInUse(devices);
        EXPECT_EQ(devices.deviceInUse, DeviceInUse::Gamepad);

        devices.mouse.Move({10.0f, 0.0f});
        UpdateDeviceInUse(devices);
        EXPECT_EQ(devices.deviceInUse, DeviceInUse::KeyboardAndMouse);
    }
}
