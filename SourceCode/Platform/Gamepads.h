#pragma once

#include <vector>

// SDL types are only declared here, so code that includes this header does not see SDL headers.
struct SDL_Gamepad;
union SDL_Event;

namespace Abomination::Input
{
    struct InputDevices;
}

namespace Abomination::Platform
{
    // The gamepads connected to the computer: they are found and lost while the game runs. The player plays with one of
    // them, the one touched last; its state fills Input::Gamepad. SDL knows the layout of every common kind (Xbox,
    // DualSense, Switch), so the game plays the same with any; only its kind is passed on, for the pictures.
    // Requires the gamepad subsystem of SDL, and must be destroyed before SDL shuts down. Move-only.
    class Gamepads
    {
    public:
        Gamepads() = default;

        Gamepads(const Gamepads&) = delete;
        Gamepads& operator=(const Gamepads&) = delete;

        Gamepads(Gamepads&& other) noexcept;
        Gamepads& operator=(Gamepads&& other) noexcept;

        ~Gamepads();

        // An event of SDL: a gamepad connected or disconnected, a button of one. Other events are left alone.
        void ProcessEvent(const SDL_Event& event, Input::InputDevices& input);

        // Once per frame, after the events: where the sticks and the triggers of the gamepad in use are. They are asked for
        // instead of followed by events, so nothing is missed after the window lost the focus.
        void ReadSticks(Input::InputDevices& input);

        // How fast the two motors of the gamepad in use turn from now on (0..1). Asked for again in every frame: when the
        // game hangs, the motors stop by themselves.
        void SetVibration(float heavy, float light);

    private:
        void Close() noexcept;

        // The gamepad the player plays with becomes this one; what was held on the one before is let go.
        void Use(SDL_Gamepad* gamepad, Input::InputDevices& input);

        // Every connected gamepad is open: a closed one sends no input.
        std::vector<SDL_Gamepad*> m_gamepads;
        SDL_Gamepad* m_gamepadInUse = nullptr;
        bool m_isVibrating = false;
    };
}
