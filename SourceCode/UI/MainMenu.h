#pragma once

#include "UI/MenuMotion.h"

#include <RmlUi/Core/EventListener.h>
#include <glm/vec4.hpp>

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace Rml
{
    class Context;
    class Element;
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

    // The fog behind an item under the mouse, for the renderer to draw (see Renderer::MenuFogRenderer).
    struct MenuFog
    {
        // The box of the item in pixels of the screen: x and y of its top left corner (from the top left), width, height.
        glm::vec4 rect{0.0f};
        // 0..1: thickens as the mouse comes onto the item, thins away after it leaves (and with the item itself).
        float strength = 0.0f;
        // A number of its own for every item, so the fogs of two items do not billow alike.
        float seed = 0.0f;
    };

    // The main menu of the game interface (Assets/UI/MainMenu.rml): two pages of items (see MenuPage), PLAY opening the
    // second. Items not available yet are grey and ignore the mouse. The items appear one by one, the one under the mouse
    // grows a little and lightens, with a fog behind it, and a press pulses before it counts (the timing is MenuMotion's).
    // A choice that leaves the menu is remembered until the application takes it (TakeChoice): the menu only tells what
    // was chosen and the application decides what happens.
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

        // Shown on the main menu screen; it takes the mouse only while it is shown. Showing it starts it over: the first
        // page, its items appearing after a while.
        void SetShown(bool isShown);

        // Once per frame while shown, with the real time of the frame: moves the items, acts on a press that is over.
        void Update(float deltaTime);

        // Esc: from the second page back to the first (true); on the first page nothing (false: Esc is the
        // application's then).
        bool GoBack();

        // The item chosen since the last call, once; None if nothing was.
        [[nodiscard]] MainMenuChoice TakeChoice();

        // The fogs behind the items under the mouse now and those it has just left.
        [[nodiscard]] std::vector<MenuFog> GetFogs();

        // Called by RmlUi for a click on an item (its id says which).
        void ProcessEvent(Rml::Event& event) override;

    private:
        // The items of the document, in the order of MenuItems (see MainMenu.cpp).
        static constexpr int ItemCount = 10;

        MainMenu() = default;

        // Acts on an item whose press is over: a page, or a choice for the application.
        void Act(int itemIndex);

        // Owned by the context.
        Rml::ElementDocument* m_document = nullptr;
        std::array<Rml::Element*, ItemCount> m_elements{};

        // The columns of the two pages (see MenuPage), in the same place: the one not shown is taken out of the layout
        // (display: none), or it would lie over the other and take its mouse.
        std::array<Rml::Element*, 2> m_pages{};

        // How far each item is lit by the mouse, 0..1 (see MenuFog::strength).
        std::array<float, ItemCount> m_hovers{};

        MenuMotion m_motion;
        bool m_isShown = false;
        MainMenuChoice m_choice = MainMenuChoice::None;
    };
}
