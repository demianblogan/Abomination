#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>

namespace Abomination::Input
{
    // Something the player or the developer wants to do, independent of which key or button does it.
    // Game code asks for actions, never for keys; InputBindings decides which inputs trigger each action,
    // so the keys can be rebound and a gamepad plays the game without changing game code.
    // New actions are added here when the game needs them.
    enum class Action : std::uint8_t
    {
        // Moving: the player walks with the first four, the free-fly camera uses all of them
        MoveForward,
        MoveBackward,
        MoveLeft,
        MoveRight,
        MoveUp,
        MoveDown,
        MoveFaster,

        // While active, the mouse turns the view even when the cursor is free (the debug overlay is open)
        LookAroundMode,

        // Player
        Fire,
        Jump,

        // Turns the flashlight on and off (see Gameplay::Flashlight).
        ToggleFlashlight,

        // Takes the weapon of a slot into the hands (see Gameplay::WeaponSwitch); the mouse wheel steps through them too.
        SelectWeapon1,
        SelectWeapon2,

        // Takes the next weapon, like a notch of the mouse wheel (a button of the gamepad).
        SelectNextWeapon,

        // While held, the weapon wheel is open (see Gameplay::WeaponWheel): the mouse chooses a weapon, letting go takes it.
        OpenWeaponWheel,

        // The letters of the story (see Gameplay::Letters): the one just found, or all of them.
        OpenLetters,

        // Application
        // Escape: in the level pauses the game (and goes on with it), in a menu goes back a page.
        Pause,

        // Switches between windowed and borderless (from exclusive fullscreen: to windowed).
        ToggleScreenMode,

        // Developer tools
        ToggleDebugOverlay,
        ToggleConsole,

        // Switches between the player and the free-fly camera (a debug "noclip" view that flies through walls).
        ToggleFreeFlyCamera,

        // Writes where the player stands and where they look, as the --start of the command line, into the log and the
        // clipboard: to show the developer a place in the level.
        CopyPlace,

        // Not an action: the number of actions above. Must stay the last value.
        Count,
    };

    inline constexpr std::size_t ActionCount = std::to_underlying(Action::Count);
}
