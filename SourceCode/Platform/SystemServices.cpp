#include "Platform/SystemServices.h"

#include <SDL3/SDL.h>

namespace Abomination::Platform
{
    std::filesystem::path GetExecutableDirectory()
    {
        // SDL owns the returned string, it must not be freed. nullptr means the folder could not be determined.
        const char* basePath = SDL_GetBasePath();
        if (basePath == nullptr)
            return std::filesystem::current_path();

        // The path is UTF-8; char8_t tells std::filesystem to decode it as UTF-8, not in the system code page.
        return std::filesystem::path(reinterpret_cast<const char8_t*>(basePath));
    }

    std::filesystem::path GetUserDataDirectory()
    {
        // SDL makes the folder and returns its path in UTF-8, which the caller frees.
        char* prefPath = SDL_GetPrefPath("Alone Bull", "Abomination");
        if (prefPath == nullptr)
            return {};
        std::filesystem::path path(reinterpret_cast<const char8_t*>(prefPath));
        SDL_free(prefPath);
        return path;
    }

    void SleepPrecisely(std::chrono::nanoseconds duration)
    {
        if (duration <= std::chrono::nanoseconds::zero())
            return;

        SDL_DelayPrecise(static_cast<Uint64>(duration.count()));
    }

    void ShowErrorDialog(const std::string& title, const std::string& message)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), message.c_str(), nullptr);
    }

    void CopyToClipboard(const std::string& text)
    {
        SDL_SetClipboardText(text.c_str());
    }
}
