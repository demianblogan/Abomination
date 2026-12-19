#pragma once

#include "Input/Keyboard.h"

#include <string>

namespace Abomination::Platform
{
    // What the KEY BINDINGS of the options write on a key (upper case, like the rest of the menu). A key is bound by its
    // place (the scancode), so it works in any layout; its label is the Latin letter the layout has there (Z at the
    // place of W on a French keyboard), and for any other letter (a Cyrillic one) or a key that is not a letter, the
    // English name of the place: "W", "SPACE", "LEFT SHIFT". SDL must be started (it knows the layout).
    [[nodiscard]] std::string GetKeyLabel(Input::Key key);
}
