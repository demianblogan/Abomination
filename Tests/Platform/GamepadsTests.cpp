#include "Input/InputDevices.h"
#include "Platform/Gamepads.h"

#include <SDL3/SDL.h>
#include <gtest/gtest.h>

#include <vector>

namespace Abomination::Platform
{
    // Plays with gamepads that do not exist: SDL can add virtual ones, which behave to the game like real ones.
    class GamepadsTest : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            // Only the virtual ones: a real gamepad connected to the computer would get in the way.
            SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
            SDL_SetHint(SDL_HINT_XINPUT_ENABLED, "0");
            SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
            SDL_SetHint(SDL_HINT_JOYSTICK_WGI, "0");
            SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, "0");
            ASSERT_TRUE(SDL_Init(SDL_INIT_GAMEPAD)) << SDL_GetError();
        }

        void TearDown() override
        {
            m_gamepads = Gamepads();
            for (const SDL_JoystickID id : m_attached)
                SDL_DetachVirtualJoystick(id);
            SDL_Quit();
        }

        // vendor and product: the numbers a real gamepad has; SDL knows the kind by them.
        SDL_JoystickID Attach(Uint16 vendor = 0, Uint16 product = 0)
        {
            SDL_VirtualJoystickDesc description;
            SDL_INIT_INTERFACE(&description);
            description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
            description.vendor_id = vendor;
            description.product_id = product;
            description.naxes = SDL_GAMEPAD_AXIS_COUNT;
            description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
            description.userdata = this;
            description.Rumble = [](void* userdata, Uint16 heavy, Uint16 light)
            {
                auto* test = static_cast<GamepadsTest*>(userdata);
                test->m_heavySpeed = heavy;
                test->m_lightSpeed = light;
                return true;
            };
            const SDL_JoystickID id = SDL_AttachVirtualJoystick(&description);
            EXPECT_NE(id, 0u) << SDL_GetError();
            m_attached.push_back(id);
            return id;
        }

        void Detach(SDL_JoystickID id)
        {
            SDL_DetachVirtualJoystick(id);
            std::erase(m_attached, id);
        }

        // One frame, as Window::ProcessEvents does it.
        void RunFrame()
        {
            m_devices.gamepad.StartFrame();
            m_devices.hasLostGamepad = false;
            SDL_Event event;
            while (SDL_PollEvent(&event))
                m_gamepads.ProcessEvent(event, m_devices);
            m_gamepads.ReadSticks(m_devices);
            Input::UpdateDeviceInUse(m_devices);
        }

        static void SetButton(SDL_JoystickID id, SDL_GamepadButton button, bool isDown)
        {
            SDL_SetJoystickVirtualButton(SDL_GetJoystickFromID(id), button, isDown);
        }

        static void SetAxis(SDL_JoystickID id, SDL_GamepadAxis axis, Sint16 value)
        {
            SDL_SetJoystickVirtualAxis(SDL_GetJoystickFromID(id), axis, value);
        }

        std::vector<SDL_JoystickID> m_attached;
        Input::InputDevices m_devices;
        Gamepads m_gamepads;
        // How fast the motors of the virtual gamepads turn.
        Uint16 m_heavySpeed = 0;
        Uint16 m_lightSpeed = 0;
    };

    TEST_F(GamepadsTest, ButtonsSticksAndTriggersReachTheGame)
    {
        const SDL_JoystickID id = Attach();
        RunFrame();

        SetButton(id, SDL_GAMEPAD_BUTTON_SOUTH, true);
        SetAxis(id, SDL_GAMEPAD_AXIS_LEFTX, 32767);
        SetAxis(id, SDL_GAMEPAD_AXIS_RIGHTY, -32768);
        SetAxis(id, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768);
        SetAxis(id, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
        RunFrame();
        EXPECT_TRUE(m_devices.gamepad.WasButtonPressed(Input::GamepadButton::South));
        EXPECT_TRUE(m_devices.gamepad.IsButtonHeld(Input::GamepadButton::RightTrigger));
        EXPECT_FALSE(m_devices.gamepad.IsButtonHeld(Input::GamepadButton::LeftTrigger));
        EXPECT_FLOAT_EQ(m_devices.gamepad.GetLeftStick().x, 1.0f);
        EXPECT_FLOAT_EQ(m_devices.gamepad.GetRightStick().y, -1.0f);
        EXPECT_EQ(m_devices.deviceInUse, Input::DeviceInUse::Gamepad);

        SetButton(id, SDL_GAMEPAD_BUTTON_SOUTH, false);
        RunFrame();
        EXPECT_FALSE(m_devices.gamepad.IsButtonHeld(Input::GamepadButton::South));
    }

    TEST_F(GamepadsTest, GamepadLostWhilePlayingIsReported)
    {
        const SDL_JoystickID id = Attach();
        RunFrame();
        SetButton(id, SDL_GAMEPAD_BUTTON_EAST, true);
        RunFrame();

        Detach(id);
        RunFrame();
        EXPECT_TRUE(m_devices.hasLostGamepad);
        EXPECT_FALSE(m_devices.gamepad.IsButtonHeld(Input::GamepadButton::East));

        RunFrame();
        EXPECT_FALSE(m_devices.hasLostGamepad);

        // Connected again, it works again.
        const SDL_JoystickID again = Attach();
        RunFrame();
        SetButton(again, SDL_GAMEPAD_BUTTON_START, true);
        RunFrame();
        EXPECT_TRUE(m_devices.gamepad.WasButtonPressed(Input::GamepadButton::Start));
    }

    TEST_F(GamepadsTest, GamepadLostWhilePlayingWithTheMouseIsNotReported)
    {
        const SDL_JoystickID id = Attach();
        RunFrame();
        Detach(id);
        RunFrame();
        EXPECT_FALSE(m_devices.hasLostGamepad);
    }

    TEST_F(GamepadsTest, MotorsTurnAndStop)
    {
        Attach();
        RunFrame();
        m_gamepads.SetVibration(1.0f, 0.5f);
        EXPECT_EQ(m_heavySpeed, 65535);
        EXPECT_NEAR(m_lightSpeed, 32767, 1);
        m_gamepads.SetVibration(0.0f, 0.0f);
        EXPECT_EQ(m_heavySpeed, 0);
        EXPECT_EQ(m_lightSpeed, 0);
    }

    TEST_F(GamepadsTest, KindIsOfTheGamepadInUse)
    {
        Attach();
        const SDL_JoystickID dualSense = Attach(0x054C, 0x0CE6);
        RunFrame();
        EXPECT_EQ(m_devices.gamepad.GetKind(), Input::GamepadKind::Xbox);
        SetButton(dualSense, SDL_GAMEPAD_BUTTON_SOUTH, true);
        RunFrame();
        EXPECT_EQ(m_devices.gamepad.GetKind(), Input::GamepadKind::PlayStation);
    }

    TEST_F(GamepadsTest, ButtonOfAnotherGamepadTakesOver)
    {
        const SDL_JoystickID first = Attach();
        const SDL_JoystickID second = Attach();
        RunFrame();
        SetButton(first, SDL_GAMEPAD_BUTTON_WEST, true);
        RunFrame();
        SetButton(second, SDL_GAMEPAD_BUTTON_NORTH, true);
        SetAxis(second, SDL_GAMEPAD_AXIS_LEFTY, 32767);
        RunFrame();
        EXPECT_FALSE(m_devices.gamepad.IsButtonHeld(Input::GamepadButton::West));
        EXPECT_TRUE(m_devices.gamepad.IsButtonHeld(Input::GamepadButton::North));
        EXPECT_FLOAT_EQ(m_devices.gamepad.GetLeftStick().y, 1.0f);
    }
}
