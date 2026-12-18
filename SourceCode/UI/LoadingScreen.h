#pragma once

#include <glm/vec4.hpp>

#include <optional>
#include <string>

namespace Rml
{
    class Context;
    class Element;
    class ElementDocument;
}

namespace Abomination::UI
{
    // What the loading screen shows of the level that loads.
    struct LoadingLevel
    {
        // The episode and the level in it, both counted from 1: "1-1".
        std::string number;
        // As the episode names it (see World::Episode::levelNames); shown in capitals.
        std::string name;
        // The picture of the level and the bars of its episode, relative to the assets; empty for none (black).
        std::string picturePath;
        std::string barPath;
    };

    // The loading screen of the game interface (Assets/UI/LoadingScreen.rml), between the main menu and the level: the
    // picture of the level between the bars of its episode, "LEVEL 1-1" and its name at the top, LOADING... and the
    // groove at the bottom; when the level is ready, PRESS ANY KEY TO CONTINUE, slowly breathing, in their place. The fill
    // of the groove is not RmlUi's: Renderer::LoadingFillRenderer draws it over the box GetFillRect gives.
    class LoadingScreen
    {
    public:
        // Loads the document into the context. If it cannot be loaded, the screen stays empty and a warning is logged.
        [[nodiscard]] static LoadingScreen Load(Rml::Context& context, const std::string& documentPath);

        void SetShown(bool isShown);

        // The level that loads now: the screen starts over with the loading.
        void SetLevel(const LoadingLevel& level);

        // The level is ready: the loading gives way to PRESS ANY KEY TO CONTINUE.
        void SetLoaded();

        // Once per frame while shown (the real time of the frame, seconds): the breathing of PRESS ANY KEY.
        void Update(float deltaTime);

        // The slot of the groove in pixels of the screen (x and y of its top left corner, width, height), as laid out
        // in the last frame; empty while the screen is hidden or the level is ready.
        [[nodiscard]] std::optional<glm::vec4> GetFillRect() const;

    private:
        Rml::ElementDocument* m_document = nullptr;
        Rml::Element* m_picture = nullptr;
        Rml::Element* m_topBar = nullptr;
        Rml::Element* m_bottomBar = nullptr;
        Rml::Element* m_levelNumber = nullptr;
        Rml::Element* m_levelName = nullptr;
        Rml::Element* m_loading = nullptr;
        Rml::Element* m_fill = nullptr;
        Rml::Element* m_press = nullptr;

        bool m_isShown = false;
        bool m_isLoaded = false;

        // Seconds since the level got ready: PRESS ANY KEY breathes by it.
        float m_loadedTime = 0.0f;
    };
}
