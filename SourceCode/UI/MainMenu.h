#pragma once

#include <RmlUi/Core/EventListener.h>

#include <memory>
#include <string>

namespace Rml
{
    class Context;
    class ElementDocument;
}

namespace Abomination::UI
{
    // What the player chose in the main menu.
    enum class MainMenuChoice
    {
        None,
        NewGame,
        Quit,
    };

    // The main menu of the game interface (Assets/UI/MainMenu.rml): New Game and Quit for now. A click on an item is
    // remembered until the application takes it (TakeChoice), so the menu only tells what was chosen and the application
    // decides what happens.
    //
    // RmlUi tells of a click through an event listener: an object whose ProcessEvent it calls. The menu is that object
    // itself, so it lives on the heap (RmlUi keeps its address) and cannot be copied or moved.
    class MainMenu final : public Rml::EventListener
    {
    public:
        // Loads the document into the context, hidden. If it cannot be loaded, the menu stays empty and a warning is
        // logged.
        [[nodiscard]] static std::unique_ptr<MainMenu> Load(Rml::Context& context, const std::string& documentPath);

        MainMenu(const MainMenu&) = delete;
        MainMenu& operator=(const MainMenu&) = delete;
        ~MainMenu() override;

        // Shown on the main menu screen; it takes the mouse only while it is shown.
        void SetShown(bool isShown);

        // The item clicked since the last call, once; None if nothing was.
        [[nodiscard]] MainMenuChoice TakeChoice();

        // Called by RmlUi for a click on an item (its id says which).
        void ProcessEvent(Rml::Event& event) override;

    private:
        MainMenu() = default;

        // Owned by the context.
        Rml::ElementDocument* m_document = nullptr;
        MainMenuChoice m_choice = MainMenuChoice::None;
    };
}
