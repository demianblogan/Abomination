#pragma once

#include "UI/MenuMotion.h"

#include <RmlUi/Core/EventListener.h>
#include <glm/vec4.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Rml
{
    class Context;
    class Element;
    class ElementDocument;
    class Event;
}

namespace Abomination::UI
{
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

    // What a menu sounds like (see MenuScreen::TakeSounds). The menus have no sound of their own: the application plays
    // these, the same in the main menu, the options and the pause menu.
    enum class MenuSound
    {
        Move,     // Another item selected, by the mouse or by the arrows.
        Press,    // An item pressed.
        Back,     // Back a page (BACK, Esc): the press, lower.
        Increase, // A value a step on: a carousel or a slider to the right, the next tab.
        Decrease, // A value a step back, to the left: the same, lower.
        Paper,    // A letter of the story unfolded.
    };

    // An item of a menu as every menu has it: its id in the document, the page it is on, and whether it can be pressed
    // at all (an item not available yet is grey and ignores the mouse and the arrows).
    struct MenuItemInfo
    {
        std::string_view id;
        MenuPage page;
        bool isAvailable = true;
    };

    // What every menu of the game does with its items (the main menu, the options, the pause menu), each menu a document of
    // its own (Assets/UI) with its items on pages in the same place. The items of a page appear one by one; one item at a
    // time is selected, by the mouse coming onto it or by the arrows, and grows a little and lightens, with a fog behind
    // it; a click or Enter presses it, and it pulses before the press counts (the timing is MenuMotion's). Then the menu
    // acts on it (Act): what its items do is the menu's own.
    //
    // A menu tells the rest of its items through the functions below it overrides: which can be pressed now, which part of
    // an item grows, what a click on a part of an item does (the options have rows of values, tabs and keys).
    //
    // RmlUi tells of a click through an event listener: an object whose ProcessEvent it calls. The menu is that object
    // itself, so it lives on the heap (RmlUi keeps its address) and cannot be copied or moved.
    class MenuScreen : public Rml::EventListener
    {
    public:
        MenuScreen(const MenuScreen&) = delete;
        MenuScreen& operator=(const MenuScreen&) = delete;
        ~MenuScreen() override;

        // Whether the menu is on the screen (it takes the mouse only then).
        [[nodiscard]] bool IsShown() const noexcept;

        // Puts the document over every document loaded before it: a menu over the menu that opens it, which takes the
        // mouse wherever it is drawn over.
        void PullToFront();

        // The keyboard: an arrow moves the selection to the next available item of the page up or down (step -1 or 1,
        // round from the last to the first), Enter presses the selected item, Esc goes back a page; left and right change
        // the selected item where it has a value (step -1 or 1).
        virtual void MoveSelection(int step);
        virtual void PressSelected();
        virtual void GoBack() = 0;
        virtual void ChangeSelected(int step);

        // Once per frame while the player uses a gamepad: something is always selected, so the player sees where they are
        // on every page. The item the mouse had selected stays selected (the mouse no longer lets go of it), or else it is
        // the first of the page.
        void KeepSelection();

        // The fogs behind the items under the mouse now and those it has just left.
        [[nodiscard]] std::vector<MenuFog> GetFogs() const;

        // Called by RmlUi for a click on an item (its id says which), and for the other events a menu listens to.
        void ProcessEvent(Rml::Event& event) override;

        // The sounds of the menu since the last call, in their order, once.
        [[nodiscard]] std::vector<MenuSound> TakeSounds();

    protected:
        // How much an item grows under the mouse; how long its light takes to fall after the mouse leaves it (seconds).
        static constexpr float HoverGrowth = 0.06f;
        static constexpr float HoverOutDuration = 0.25f;

        // Moves value towards target by at most step.
        [[nodiscard]] static float MoveTowards(float value, float target, float step);

        MenuScreen() = default;

        // Loads the document into the context, hidden, and finds its items (in the order of items, which must outlive the
        // menu) and its pages (each a page and the id of its element). Every available item reports its clicks. Returns
        // false, with a warning in the log, if the document cannot be loaded: the menu stays empty then.
        bool LoadDocument(Rml::Context& context, const std::string& documentPath, std::span<const MenuItemInfo> items,
                          std::span<const std::pair<MenuPage, std::string_view>> pages);

        // Shows the menu from the beginning: firstPage, its items appearing after firstDelay (see MenuMotion::Start).
        // Hides it.
        void Show(MenuPage firstPage, float firstDelay, float stagger = MenuMotion::RevealStagger);
        void Hide();

        // Once per frame while shown, with the real time of the frame: moves the items, acts on a press that is over,
        // lights the selected item and fades the others, then lets the menu update the rest of its page (UpdatePage).
        void UpdateItems(float deltaTime);

        // The selection a step down (1) or up (-1) among the available items of the page, round from the last to the
        // first. Selects an item (or none), by the mouse or by the keyboard. Presses an item: it pulses, and the menu acts
        // on it when the pulse is over (nothing if it has not fully appeared, or something else is happening).
        void MoveAmongItems(int step);
        void Select(std::optional<int> itemIndex, bool isByMouse);
        void PressItem(int itemIndex);
        // Presses an item that has appeared, with its sound (BACK sounds as going back); nothing while the menu cannot
        // take a press.
        void PressWithSound(int itemIndex);
        // A sound of the menu, for the application to play (see TakeSounds).
        void QueueSound(MenuSound sound);
        // Whether the item goes back a page: BACK, whose id is "back" or ends with "-back".
        [[nodiscard]] bool IsBackItem(int itemIndex) const;

        // The items: their count, one of them, the index of the one with an id (it is there: the ids are the menu's own),
        // the place of an item among those of its page (from 0 at the top), the place of the last item of a page.
        [[nodiscard]] int GetItemCount() const noexcept;
        [[nodiscard]] const MenuItemInfo& GetItem(int itemIndex) const;
        [[nodiscard]] int FindItem(std::string_view id) const;
        [[nodiscard]] int FindPlaceOnPage(int itemIndex) const;
        [[nodiscard]] int FindLastPlace(MenuPage page) const;
        // The element of an item (nullptr if the document has none), the element of a page.
        [[nodiscard]] Rml::Element* GetItemElement(int itemIndex) const;
        [[nodiscard]] Rml::Element* GetPageElement(MenuPage page) const;
        // Whether the selected item is on the page shown.
        [[nodiscard]] bool IsSelectedOnPage() const;

        // What a menu tells of its items.
        //
        // The menu acts on an item whose press is over.
        virtual void Act(int itemIndex) = 0;
        // Whether an item can be pressed now (by default: whether it is available at all).
        [[nodiscard]] virtual bool IsItemAvailable(int itemIndex) const;
        // An item that can be selected, but is grey (an option that cannot be changed now).
        [[nodiscard]] virtual bool IsItemDimmed(int itemIndex) const;
        // The part of an item that grows when it is lit (by default the whole item; none for an item that grows its parts
        // by itself, from how lit it is, how far it has appeared and the time of the frame).
        [[nodiscard]] virtual Rml::Element* FindGrowingPart(int itemIndex, float hover, float reveal, float deltaTime);
        // Whether the mouse may select items now (not while the options wait for a key).
        [[nodiscard]] virtual bool CanMouseSelect() const;
        // The item selected when a page comes, if any (BACK on a page that has nothing else, NO on a question).
        [[nodiscard]] virtual std::optional<int> FindFirstSelected(MenuPage page) const;
        // Whether an item has a fog behind it when it is lit.
        [[nodiscard]] virtual bool HasFog(int itemIndex) const;
        // A page kept seen, still, while another one is over it (by default the page under a question, see AskQuestion).
        [[nodiscard]] virtual std::optional<MenuPage> GetKeptPage() const;
        // A click on an item (or a press of the button on it: event says which) that has appeared, when nothing else is
        // happening. By default a click selects the item and presses it.
        virtual void ProcessItemEvent(int itemIndex, Rml::Event& event);
        // The rest of the page, after the items, every frame (by default nothing).
        virtual void UpdatePage(float deltaTime);

        // A question over a page (MenuPage::Question, the page "warning-page" of the document with its YES and NO,
        // "warning-yes" and "warning-no", and the dark under it, "warning-shade", see Menu.rcss): it comes in over
        // pageUnder, which stays seen, still, under it, and when the question goes back to it, until it has appeared
        // again (it would fade out and in otherwise); going anywhere else, it fades out with the question. NO is selected
        // first, so a quick Enter loses nothing; the arrows left and right go between YES and NO; it has no fog (its frame
        // is behind its answers). The page it was asked over.
        void AskQuestion(MenuPage pageUnder);
        [[nodiscard]] MenuPage GetQuestionedPage() const noexcept;

        // Owned by the context.
        Rml::ElementDocument* m_document = nullptr;
        MenuMotion m_motion;
        // The selected item, and whether the mouse selected it (then it is no longer selected when the mouse leaves it;
        // an item the keyboard selected stays).
        std::optional<int> m_selected;
        bool m_isSelectedByMouse = false;

    private:
        std::span<const MenuItemInfo> m_items;
        std::vector<Rml::Element*> m_elements;
        // The pages, in the same place: the ones not shown are taken out of the layout (display: none), or they would lie
        // over the shown one and take its mouse.
        std::vector<std::pair<MenuPage, Rml::Element*>> m_pages;
        // How far each item is lit by the mouse, 0..1 (see MenuFog::strength). Which items were under the mouse last
        // frame: the mouse selects an item when it comes onto it, so it does not take the selection back from the arrows
        // while it rests.
        std::vector<float> m_hovers;
        std::vector<bool> m_wereHovered;
        // The page the selection belongs to: on a new page it starts over.
        MenuPage m_selectionPage = MenuPage::None;
        // The question (see AskQuestion): the dark under it, the page it was asked over and whether that page is kept.
        Rml::Element* m_questionShade = nullptr;
        MenuPage m_questionedPage = MenuPage::None;
        bool m_isQuestionedPageKept = false;
        bool m_isShown = false;
        // The sounds not taken yet (see TakeSounds).
        std::vector<MenuSound> m_sounds;
    };
}
