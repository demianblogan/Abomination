#include "Platform/KeyLabels.h"

#include <SDL3/SDL_keyboard.h>

#include <cctype>
#include <format>

namespace Abomination::Platform
{
    std::string GetKeyLabel(Input::Key key)
    {
        // The key the current layout has at this place, as a modifier-less press would give it: 'z' at the place of W on
        // an AZERTY keyboard, a Cyrillic letter (a large number) on a Russian one.
        const auto scancode = static_cast<SDL_Scancode>(key);
        const SDL_Keycode keycode = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
        if (keycode >= SDLK_A && keycode <= SDLK_Z)
            return std::string(1, static_cast<char>('A' + (keycode - SDLK_A)));

        // The English name of the place, as on a US keyboard: "Space", "Left Shift".
        std::string name = SDL_GetScancodeName(scancode);
        if (name.empty())
            return std::format("KEY {}", static_cast<int>(key));
        for (char& letter : name)
            letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
        return name;
    }
}
