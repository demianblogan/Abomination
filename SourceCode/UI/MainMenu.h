#pragma once

#include "Platform/WindowSizing.h"
#include "UI/DisplayOptionRows.h"
#include "UI/GameOptions.h"
#include "UI/MenuMotion.h"

#include <RmlUi/Core/EventListener.h>
#include <glm/vec4.hpp>

#include <array>
#include <functional>
#include <memory>
#include <optional>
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

    // The main menu of the game interface (Assets/UI/MainMenu.rml): its pages (see MenuPage), PLAY, OPTIONS and CREDITS
    // opening the others. Items not available yet are grey and ignore the mouse and the arrows. The items appear one by one;
    // one item at a time is selected, by the mouse coming onto it or by the arrows, and grows a little and lightens, with a
    // fog behind it; a click or Enter presses it, and it pulses before the press counts (the timing is MenuMotion's).
    // A choice that leaves the menu is remembered until the application takes it (TakeChoice): the menu only tells what
    // was chosen and the application decides what happens.
    //
    // The options: a page of rows, each a carousel (◄ VALUE ►) the arrow keys, the arrows of the row and Enter move (see
    // DisplayOptionRows), with a letter beside the selected row telling what it does. The menu keeps a copy of the
    // options and of the ones saved; the application takes every change at once (TakeChangedOptions), so the player sees
    // it, and saves them when SAVE is pressed (TakeOptionsToSave). SAVE is grey while nothing differs from the saved ones;
    // leaving the page with changes not saved asks whether to save them, over the page.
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

        // The keyboard: an arrow moves the selection to the next available item of the page up or down (step -1 or 1, round
        // from the last to the first), Enter presses the selected item, Esc goes back to the first page.
        void MoveSelection(int step);
        void PressSelected();
        void GoBack();

        // The keys left and right: the value of the selected row of options a step back or on (step -1 or 1).
        void ChangeSelected(int step);

        // The options as they are saved (at the start, or changed elsewhere: Alt+Enter), and the resolutions of the monitor.
        void SetOptions(const GameOptions& options);
        void SetDisplayResolutions(const Platform::DisplayResolutions& resolutions);

        // The options, once after every change in the menu; and once when the player has saved them.
        [[nodiscard]] std::optional<GameOptions> TakeChangedOptions();
        [[nodiscard]] bool TakeOptionsToSave();

        // How much of the title of the menu is seen, 0..1: the pages of options have a title of their own.
        [[nodiscard]] float GetTitleOpacity() const noexcept;

        // The item chosen since the last call, once; None if nothing was.
        [[nodiscard]] MainMenuChoice TakeChoice();

        // The fogs behind the items under the mouse now and those it has just left.
        [[nodiscard]] std::vector<MenuFog> GetFogs();

        // Called by RmlUi for a click on an item (its id says which).
        void ProcessEvent(Rml::Event& event) override;

    private:
        // The items of the document, in the order of MenuItems (see MainMenu.cpp).
        static constexpr int ItemCount = 28;

        // The parts of a row of options the menu fills in.
        struct RowElements
        {
            Rml::Element* name = nullptr;
            Rml::Element* text = nullptr;
            Rml::Element* bar = nullptr;
            Rml::Element* decrease = nullptr;
            Rml::Element* increase = nullptr;
            std::array<Rml::Element*, OptionStepCount> steps{};
            // The text shown last, so it is set again only when it changes (that lays the row out anew).
            std::string shownText;
        };

        MainMenu() = default;

        // Acts on an item whose press is over: a page, or a choice for the application.
        void Act(int itemIndex);

        // The selection a step down (1) or up (-1) among the available items of the page, round from the last to the first.
        void MoveAmongItems(int step);

        // Selects an item (or none), by the mouse or by the keyboard.
        void Select(std::optional<int> itemIndex, bool isByMouse);

        // Whether an item can be pressed: not one of those coming later, and not SAVE with nothing to save.
        [[nodiscard]] bool IsItemAvailable(int itemIndex) const;
        [[nodiscard]] bool HasUnsavedOptions() const;

        // BACK (or Esc) on a page: to the page above it, asking first on the display options with changes not saved.
        void LeavePage(MenuPage page);

        // Changes a row of display options, through the function of DisplayOptionRows: the options change at once.
        void ChangeRow(const std::function<bool(DisplayOptions&)>& change);

        // The options saved, or back as they were saved.
        void SaveOptions();
        void DiscardOptions();

        // Shows the rows of options, the letter of the selected one, the title of the page and the dark behind it.
        void UpdateOptions(float deltaTime);

        // Owned by the context.
        Rml::ElementDocument* m_document = nullptr;
        std::array<Rml::Element*, ItemCount> m_elements{};

        // The pages (see MenuPage), in the same place: the ones not shown are taken out of the layout (display: none), or
        // they would lie over the shown one and take its mouse. The letter of the Credits page.
        std::array<Rml::Element*, 6> m_pages{};
        Rml::Element* m_creditsLetter = nullptr;

        // The pages of options: the rows, the letter of the hint, the title, the dark on the left of the screen and the
        // darker one under the warning.
        std::array<RowElements, DisplayRowCount> m_rows{};
        Rml::Element* m_hint = nullptr;
        Rml::Element* m_hintTitle = nullptr;
        Rml::Element* m_hintText = nullptr;
        Rml::Element* m_displayTitle = nullptr;
        Rml::Element* m_optionsShade = nullptr;
        Rml::Element* m_warningShade = nullptr;

        // Where the letter is (dp from the top; it slides to the selected row) and how much of it is seen.
        float m_hintTop = 0.0f;
        float m_hintOpacity = 0.0f;
        // How much of the title of the menu is seen (see GetTitleOpacity); the dark behind the options is its opposite.
        float m_titleOpacity = 1.0f;

        GameOptions m_options;
        Platform::DisplayResolutions m_resolutions;
        GameOptions m_savedOptions;
        bool m_areOptionsChanged = false;
        bool m_areOptionsToSave = false;
        // The display options stay seen under the warning, and when it goes back to them, until they have appeared again
        // (the page would fade out and in otherwise).
        bool m_isDisplayKept = false;

        // The selected item, and whether the mouse selected it (then it is no longer selected when the mouse leaves it;
        // an item the keyboard selected stays). Which items were under the mouse last frame: the mouse selects an item
        // when it comes onto it, so it does not take the selection back from the arrows while it rests.
        std::optional<int> m_selected;
        bool m_isSelectedByMouse = false;
        std::array<bool, ItemCount> m_wereHovered{};
        // The page the selection belongs to: on a new page it starts over.
        MenuPage m_selectionPage = MenuPage::Main;

        // How far each item is lit by the mouse, 0..1 (see MenuFog::strength).
        std::array<float, ItemCount> m_hovers{};

        MenuMotion m_motion;
        bool m_isShown = false;
        MainMenuChoice m_choice = MainMenuChoice::None;
    };
}
