#pragma once

#include <optional>

namespace Abomination::UI
{
    // A page of a menu (the main menu, the options, the pause menu): its own list of items.
    enum class MenuPage
    {
        // No items: a menu that has given the screen to another one over it (the main menu while the options are open),
        // or one that has closed (the options, after their BACK).
        None,
        // PLAY, OPTIONS, ACHIEVEMENTS, CREDITS, QUIT.
        Main,
        // NEW GAME, CONTINUE, LOAD GAME, SELECT LEVEL, BACK.
        Play,
        // The letter of the author, and BACK.
        Credits,
        // DISPLAY, GRAPHICS, AUDIO, CONTROLS, GAMEPLAY, BACK.
        Options,
        // The rows of the display options, SAVE, RESET TO DEFAULTS, BACK.
        Display,
        // A question over a page, YES and NO (see MenuScreen::AskQuestion): whether to save the options left unsaved,
        // whether to restart the level, whether to leave it for the main menu.
        Question,
        // The strip of the tabs of the graphics options, the rows of the tab chosen, SAVE, RESET TO DEFAULTS, BACK.
        Graphics,
        // The rows of the volumes, SAVE, RESET TO DEFAULTS, BACK.
        Audio,
        // The strip of the tabs of the controls, the rows of the mouse or the lines of the keys, SAVE, RESET, BACK.
        Controls,
        // The strip of the tabs of the gameplay options, the rows of the tab chosen, SAVE, RESET TO DEFAULTS, BACK.
        Gameplay,
        // The language, SAVE, RESET TO DEFAULTS, BACK.
        Language,
        // The pause menu: RESUME, RESTART LEVEL, SAVE, LOAD, OPTIONS, MAIN MENU.
        Pause,
        // The journal of the letters of the story: sixteen of them, and BACK.
        Letters,
        // A letter of the story, and BACK.
        Letter,
    };

    // The timing of the items of the main menu, apart from RmlUi (so it can be tested): when each item of the page has
    // appeared, the pulse of the item pressed and when the press counts, and the change of pages (the items of the old
    // page fade out, those of the new one appear one by one). Items are counted from 0 at the top of their page. The
    // menu (see MainMenu) applies the numbers to its elements.
    class MenuMotion
    {
    public:
        // The first page waits a while after the menu is shown, so the scene and the title are seen alone first.
        static constexpr float FirstDelay = 1.0f;
        // Each item begins to appear this much after the one above it, and takes RevealDuration to.
        static constexpr float RevealStagger = 0.08f;
        static constexpr float RevealDuration = 0.25f;
        // The items of a page fade out in this time before the next page appears.
        static constexpr float LeaveDuration = 0.2f;
        // The pulse of an item pressed; the press counts when it is over.
        static constexpr float PressDuration = 0.2f;

        // From the beginning: the first page, nothing shown yet, waiting firstDelay (the main menu) or less (the options,
        // which appear as soon as the page under them has faded out). A page of many items has them appear quicker one after
        // another (stagger).
        void Start(MenuPage firstPage = MenuPage::Main, float firstDelay = FirstDelay, float stagger = RevealStagger);

        // Moves the time on by deltaTime seconds.
        void Update(float deltaTime);

        // The page whose items are on the screen (the old one while it fades out).
        [[nodiscard]] MenuPage GetPage() const noexcept;

        // The page coming next while this one fades out; empty otherwise.
        [[nodiscard]] std::optional<MenuPage> GetNextPage() const noexcept;

        // How far an item of the page on the screen has appeared, 0..1 (and how little is left of it while the page fades
        // out).
        [[nodiscard]] float GetReveal(int item) const noexcept;

        // Whether an item may be pressed now: not while another one pulses, nor while the page changes.
        [[nodiscard]] bool CanPress() const noexcept;

        // Presses an item of the page on the screen: it pulses for PressDuration (nothing if CanPress is false).
        void Press(int item);

        // The pulse of an item: 0 at rest, rising to 1 halfway through its press and falling back.
        [[nodiscard]] float GetPulse(int item) const noexcept;

        // The item whose press is over since the last call, once.
        [[nodiscard]] std::optional<int> TakePressed();

        // Changes the page: the items of this one fade out, then those of page appear one by one.
        void GoTo(MenuPage page);

    private:
        MenuPage m_page = MenuPage::Main;
        // The seconds since the page began to appear (its items appear by them), less the wait before the first one.
        float m_pageTime = 0.0f;
        float m_pageDelay = FirstDelay;
        float m_stagger = RevealStagger;

        // The page to change to, while this one fades out (for the seconds of m_leaveTime so far).
        std::optional<MenuPage> m_nextPage;
        float m_leaveTime = 0.0f;

        // The item pulsing, for the seconds of m_pressTime so far; the item whose press is over, until it is taken.
        std::optional<int> m_pressedItem;
        float m_pressTime = 0.0f;
        std::optional<int> m_finishedItem;
    };
}
