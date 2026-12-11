#pragma once

namespace Abomination::Input
{
    class InputBindings;
}

namespace Abomination::UI
{
    // The Controls window of the debug overlay (Tools > Controls): every action with the keys and buttons that do it, in
    // groups (movement, the player, the game, the developer tools), read from the bindings, so it never goes out of
    // date; then what is not an action (the mouse turns the view, any key after GAME OVER starts again).
    //
    // Draws the window while *isOpen is true; its close button sets *isOpen to false.
    void DrawControlsWindow(bool* isOpen, const Input::InputBindings& bindings);
}
