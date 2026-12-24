#include "Platform/Gamepads.h"

#include "Core/Logging/Log.h"
#include "Input/InputDevices.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace Abomination::Platform
{
    using Core::LogCategory;
    using Core::LogLevel;
    using Input::GamepadButton;

    // The values of Input::GamepadButton are those of SDL (see Input/Gamepad.h).
    static_assert(std::to_underlying(GamepadButton::South) == SDL_GAMEPAD_BUTTON_SOUTH);
    static_assert(std::to_underlying(GamepadButton::North) == SDL_GAMEPAD_BUTTON_NORTH);
    static_assert(std::to_underlying(GamepadButton::Start) == SDL_GAMEPAD_BUTTON_START);
    static_assert(std::to_underlying(GamepadButton::RightShoulder) == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    static_assert(std::to_underlying(GamepadButton::DPadRight) == SDL_GAMEPAD_BUTTON_DPAD_RIGHT);

    namespace
    {
        // An axis of SDL is a whole number from -32768 to 32767 (a trigger from 0); as a share of the way it is -1..1.
        float ReadAxis(SDL_Gamepad* gamepad, SDL_GamepadAxis axis)
        {
            constexpr float GreatestValue = 32767.0f;
            return std::max(static_cast<float>(SDL_GetGamepadAxis(gamepad, axis)) / GreatestValue, -1.0f);
        }

        // The name of a gamepad for the log; SDL may not know it.
        std::string_view GetName(SDL_Gamepad* gamepad)
        {
            const char* name = SDL_GetGamepadName(gamepad);
            return name != nullptr ? name : "unknown";
        }

        // The kind of a gamepad by what SDL makes of it: the ones of PlayStation, everything else like an Xbox one.
        Input::GamepadKind GetKind(SDL_Gamepad* gamepad)
        {
            switch (SDL_GetGamepadType(gamepad))
            {
                case SDL_GAMEPAD_TYPE_PS3:
                case SDL_GAMEPAD_TYPE_PS4:
                case SDL_GAMEPAD_TYPE_PS5:
                    return Input::GamepadKind::PlayStation;
                default:
                    return Input::GamepadKind::Xbox;
            }
        }

        // A button of SDL as one of the game: the ones the game does not know (paddles, the touchpad) are none. The
        // triggers of the game come right after the D-pad, where SDL has other buttons.
        bool IsButtonOfGame(Uint8 button)
        {
            return button <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
        }
    }

    Gamepads::Gamepads(Gamepads&& other) noexcept
        : m_gamepads(std::exchange(other.m_gamepads, {}))
        , m_gamepadInUse(std::exchange(other.m_gamepadInUse, nullptr))
        , m_isVibrating(std::exchange(other.m_isVibrating, false))
    {}

    Gamepads& Gamepads::operator=(Gamepads&& other) noexcept
    {
        if (this != &other)
        {
            Close();
            m_gamepads = std::exchange(other.m_gamepads, {});
            m_gamepadInUse = std::exchange(other.m_gamepadInUse, nullptr);
            m_isVibrating = std::exchange(other.m_isVibrating, false);
        }
        return *this;
    }

    Gamepads::~Gamepads()
    {
        Close();
    }

    void Gamepads::Close() noexcept
    {
        for (SDL_Gamepad* gamepad : m_gamepads)
            SDL_CloseGamepad(gamepad);
        m_gamepads.clear();
        m_gamepadInUse = nullptr;
    }

    void Gamepads::Use(SDL_Gamepad* gamepad, Input::InputDevices& input)
    {
        if (gamepad == m_gamepadInUse)
            return;
        input.gamepad.ReleaseAll();
        SetVibration(0.0f, 0.0f);
        m_gamepadInUse = gamepad;
        if (gamepad != nullptr)
            input.gamepad.SetKind(GetKind(gamepad));
    }

    void Gamepads::ProcessEvent(const SDL_Event& event, Input::InputDevices& input)
    {
        switch (event.type)
        {
            // Also sent at the start for every gamepad already there.
            case SDL_EVENT_GAMEPAD_ADDED:
            {
                SDL_Gamepad* gamepad = SDL_OpenGamepad(event.gdevice.which);
                if (gamepad == nullptr)
                {
                    Core::Log::Write(LogCategory::Platform, LogLevel::Warning, "Gamepad not opened: {}", SDL_GetError());
                    break;
                }
                // SDL counts how many times a gamepad was opened: one here already is closed again.
                if (std::ranges::contains(m_gamepads, gamepad))
                {
                    SDL_CloseGamepad(gamepad);
                    break;
                }
                m_gamepads.push_back(gamepad);
                if (m_gamepadInUse == nullptr)
                    Use(gamepad, input);
                Core::Log::Write(LogCategory::Platform, LogLevel::Info, "Gamepad connected: {}", GetName(gamepad));
                break;
            }

            case SDL_EVENT_GAMEPAD_REMOVED:
            {
                SDL_Gamepad* gamepad = SDL_GetGamepadFromID(event.gdevice.which);
                const auto found = std::ranges::find(m_gamepads, gamepad);
                if (gamepad == nullptr || found == m_gamepads.end())
                    break;
                Core::Log::Write(LogCategory::Platform, LogLevel::Info, "Gamepad disconnected: {}", GetName(gamepad));
                m_gamepads.erase(found);
                if (gamepad == m_gamepadInUse)
                {
                    Use(m_gamepads.empty() ? nullptr : m_gamepads.back(), input);
                    // Only if the player was playing with it, not with the mouse while it lay on the table.
                    input.hasLostGamepad = input.deviceInUse == Input::DeviceInUse::Gamepad;
                }
                SDL_CloseGamepad(gamepad);
                break;
            }

            // The first button of another gamepad takes the game over.
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                if (SDL_Gamepad* gamepad = SDL_GetGamepadFromID(event.gbutton.which);
                    std::ranges::contains(m_gamepads, gamepad) && IsButtonOfGame(event.gbutton.button))
                {
                    Use(gamepad, input);
                    input.gamepad.PressButton(static_cast<GamepadButton>(event.gbutton.button));
                }
                break;

            case SDL_EVENT_GAMEPAD_BUTTON_UP:
                if (SDL_GetGamepadFromID(event.gbutton.which) == m_gamepadInUse && IsButtonOfGame(event.gbutton.button))
                    input.gamepad.ReleaseButton(static_cast<GamepadButton>(event.gbutton.button));
                break;
        }
    }

    void Gamepads::ReadSticks(Input::InputDevices& input)
    {
        if (m_gamepadInUse == nullptr)
            return;
        input.gamepad.SetSticks({ReadAxis(m_gamepadInUse, SDL_GAMEPAD_AXIS_LEFTX),
                                 ReadAxis(m_gamepadInUse, SDL_GAMEPAD_AXIS_LEFTY)},
                                {ReadAxis(m_gamepadInUse, SDL_GAMEPAD_AXIS_RIGHTX),
                                 ReadAxis(m_gamepadInUse, SDL_GAMEPAD_AXIS_RIGHTY)});
        input.gamepad.SetTriggers(ReadAxis(m_gamepadInUse, SDL_GAMEPAD_AXIS_LEFT_TRIGGER),
                                  ReadAxis(m_gamepadInUse, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    }

    void Gamepads::SetVibration(float heavy, float light)
    {
        // The motors turn this long after the last frame that asked for it (milliseconds).
        constexpr Uint32 Duration = 250;
        // The speed goes in steps: sending every tiny change to the gamepad takes time, and nobody feels it.
        constexpr float StepCount = 32.0f;
        const auto toSpeed = [](float level)
        {
            return static_cast<Uint16>(std::round(std::clamp(level, 0.0f, 1.0f) * StepCount) / StepCount * 65535.0f);
        };

        const Uint16 heavySpeed = toSpeed(heavy);
        const Uint16 lightSpeed = toSpeed(light);
        const bool isVibrating = heavySpeed > 0 || lightSpeed > 0;
        // SDL sends the gamepad only what changes; standing motors are not told to stand again.
        if (m_gamepadInUse != nullptr && (isVibrating || m_isVibrating))
            SDL_RumbleGamepad(m_gamepadInUse, heavySpeed, lightSpeed, Duration);
        m_isVibrating = isVibrating;
    }
}
