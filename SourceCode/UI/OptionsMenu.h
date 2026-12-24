#pragma once

#include "Platform/WindowSizing.h"
#include "UI/AudioOptionRows.h"
#include "UI/ControlOptionRows.h"
#include "UI/DisplayOptionRows.h"
#include "UI/GameOptions.h"
#include "UI/GamepadLetter.h"
#include "UI/GameplayOptionRows.h"
#include "UI/GraphicsOptionRows.h"
#include "UI/LanguageOptionRows.h"
#include "UI/MenuScreen.h"
#include "UI/OptionPictures.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>

namespace Abomination::UI
{
    // The options of the game (Assets/UI/Options.rml), one menu for the main menu and the pause menu: either opens it
    // over itself, its own items gone, and comes back when it closes. The first page is the list of the sections (DISPLAY,
    // GRAPHICS, AUDIO, CONTROLS, GAMEPLAY, LANGUAGE, BACK); BACK there closes the options.
    //
    // A section is a page of rows, each a carousel (◄ VALUE ►) the arrow keys, the arrows of the row and Enter move (see
    // DisplayOptionRows and GraphicsOptionRows), with a letter beside the selected row telling what it does. The Graphics,
    // Controls and Gameplay pages have their rows on tabs, in a strip above the first row: the arrows up and down go to it
    // like to a row, left and right there choose the tab. KEY BINDINGS of the Controls page is a list of the actions in a
    // window of seven lines that scrolls, each with two keys: left and right choose one, Enter (or a click on it) waits for
    // a new key, which the application gives (BindInput); a key another action has is refused, its key shaking red, and the
    // words under the list say whose it is. GAMEPAD has the gamepad drawn in its letter (see GamepadLetter).
    //
    // The menu keeps a copy of the options and of the ones saved; the application takes every change at once
    // (TakeChangedOptions), so the player sees it, and saves them when SAVE is pressed (TakeOptionsToSave). SAVE is grey
    // while nothing differs from the saved ones; leaving a section with changes not saved asks whether to save them, over
    // the page.
    class OptionsMenu final : public MenuScreen
    {
    public:
        // Loads the document into the context, hidden. If it cannot be loaded, the menu stays empty and a warning is
        // logged.
        [[nodiscard]] static std::unique_ptr<OptionsMenu> Load(Rml::Context& context, const std::string& documentPath);

        // Opens the options on the list of the sections, its items appearing after firstDelay seconds (the menu under them
        // fades out meanwhile). Closes them at once (the screen leaving).
        void Open(float firstDelay);
        void Close();

        // Once, when BACK on the list of the sections is pressed: the options fade out, and the menu under them may come
        // back meanwhile.
        [[nodiscard]] bool TakeClosing();

        // Once per frame while open, with the real time of the frame: moves the items, acts on a press that is over.
        void Update(float deltaTime);

        // The keyboard (see MenuScreen): KEY BINDINGS goes through its lines first; YES and NO of the question stand
        // side by side; Esc goes a page back (asking first on a section with changes not saved).
        void MoveSelection(int step) override;
        void PressSelected() override;
        void GoBack() override;
        void ChangeSelected(int step) override;

        // KEY BINDINGS: whether a key of a line waits for a new key; the key or the button of the mouse pressed for it (a
        // key another action has is refused, and it goes on waiting); Esc: it stays as it was. Delete empties the key
        // chosen; the wheel of the mouse scrolls the list (notches, positive away from the player: up).
        [[nodiscard]] bool IsWaitingForInput() const noexcept;
        void BindInput(const BoundInput& input);
        void CancelBinding();
        void ClearSelectedBinding();
        void Scroll(float notches);
        // Whether a button of the mouse is held now. A button of the mouse bound to an action is let go over the menu, a
        // click RmlUi reports: the menu takes no click until the buttons are free again.
        void SetMouseHeld(bool isHeld);
        // The gamepad as it is now: its picture on the GAMEPAD tab lights what is held.
        void SetGamepad(const Input::Gamepad& gamepad);

        // Whether the options were changed and not saved yet: leaving a page asks about them.
        [[nodiscard]] bool HasUnsavedOptions() const;
        // The game is to go on with such options: asks about them, if it is not asking already.
        void AskToSave();

        // The options as they are saved (at the start, or changed elsewhere: Alt+Enter), and the resolutions of the monitor.
        void SetOptions(const GameOptions& options);
        // The graphics options RESET TO DEFAULTS gives (they depend on the video card, see GetDefaultGraphicsOptions).
        void SetDefaultGraphicsOptions(const GraphicsOptions& options);
        void SetDisplayResolutions(const Platform::DisplayResolutions& resolutions);
        // The options, once after every change in the menu; and once when the player has saved them.
        [[nodiscard]] std::optional<GameOptions> TakeChangedOptions();
        [[nodiscard]] bool TakeOptionsToSave();
        // How much of the title of the menu under the options is seen, 0..1: the sections have a title of their own (1
        // while the options are closed, and on the list of the sections).
        [[nodiscard]] float GetTitleOpacity() const noexcept;

        // Called by RmlUi for a click on an item, a press on a slider, and the mouse moving or let go over the document (a
        // slider held follows it).
        void ProcessEvent(Rml::Event& event) override;

    private:
        // The most rows a page of options has (the Audio page).
        static constexpr int MaxRowCount = 7;

        // The parts of a row of options the menu fills in.
        struct RowElements
        {
            Rml::Element* name = nullptr;
            Rml::Element* text = nullptr;
            // The slider: its whole (shown instead of the text), the track the mouse clicks and drags along, the fill
            // and the knob the menu moves along it, and its number.
            Rml::Element* bar = nullptr;
            Rml::Element* track = nullptr;
            Rml::Element* fill = nullptr;
            Rml::Element* knob = nullptr;
            Rml::Element* number = nullptr;
            Rml::Element* decrease = nullptr;
            Rml::Element* increase = nullptr;
            // The texts shown last, so they are set again only when they change (that lays the row out anew).
            std::string shownText;
            std::string shownName;
            // The seconds left of the kick of each arrow after the value moved its way (see ArrowKickDuration).
            float decreaseKick = 0.0f;
            float increaseKick = 0.0f;
        };

        // The parts of a page of options the menu fills in: its rows, the letter of the hint and its title.
        struct OptionsPageElements
        {
            std::array<RowElements, MaxRowCount> rows{};
            Rml::Element* hint = nullptr;
            Rml::Element* hintTitle = nullptr;
            Rml::Element* hintText = nullptr;
            // The picture of the hint and the names of its values under it (see OptionPictures.h); nullptr on the pages
            // without pictures.
            Rml::Element* hintPicture = nullptr;
            Rml::Element* hintValues = nullptr;
            Rml::Element* title = nullptr;
            // The words of the hint shown last (RmlUi gives its text back written its own way, so it is kept here).
            std::string shownHint;
            // The picture shown last, empty in a small letter.
            std::string shownPicture;
            // The names of the values under it, as shown last.
            std::string shownValues;
            // The pictures loaded for the row they belong to: given back when another row is selected.
            std::string pictureRow;
            std::vector<std::string> loadedPictures;
        };

        // Shows the picture of the value chosen in the letter of the hint, with the names of all values under it, and makes
        // the letter large; without a picture, small.
        static void ShowHintPicture(OptionsPageElements& page, std::string_view row,
                                    const std::optional<OptionPicture>& picture);

        // A key of a line of KEY BINDINGS: its cap, the name in it, the small mouse before a button of the mouse.
        struct KeyCapElements
        {
            Rml::Element* cell = nullptr;
            Rml::Element* cap = nullptr;
            Rml::Element* label = nullptr;
            Rml::Element* mouse = nullptr;
            std::string shownLabel;
            std::string shownMouse;
        };

        // One of the seven lines of the window of KEY BINDINGS: the name of its action and its two keys, or the rule
        // above the keys that cannot be changed (see GetSlotLine).
        struct BindingLineElements
        {
            Rml::Element* name = nullptr;
            Rml::Element* rule = nullptr;
            std::array<KeyCapElements, 2> keys{};
            std::string shownName;
        };

        OptionsMenu() = default;

        // What the options tell of their items (see MenuScreen).
        void Act(int itemIndex) override;
        [[nodiscard]] bool IsItemAvailable(int itemIndex) const override;
        [[nodiscard]] bool IsItemDimmed(int itemIndex) const override;
        [[nodiscard]] Rml::Element* FindGrowingPart(int itemIndex, float hover, float reveal, float deltaTime) override;
        [[nodiscard]] bool CanMouseSelect() const override;
        [[nodiscard]] bool HasFog(int itemIndex) const override;
        void ProcessItemEvent(int itemIndex, Rml::Event& event) override;
        // Shows the rows of options, the letter of the selected one, the title of the page and the dark behind it.
        void UpdatePage(float deltaTime) override;

        // BACK (or Esc) on a page: to the page above it, asking first on a page of options with changes not saved; the
        // options closing from the list of the sections.
        void LeavePage(MenuPage page);

        // The pages of options: the parts of one (nullptr for other pages), a row of one as it shows the options.
        [[nodiscard]] OptionsPageElements* FindOptionsPage(MenuPage page);
        [[nodiscard]] const OptionsPageElements* FindOptionsPage(MenuPage page) const;
        [[nodiscard]] OptionRowView DescribeRow(MenuPage page, int row) const;
        // Changes a row of options a step (see ChangeDisplayRow and ChangeGraphicsRow), or sets a bar to so many steps:
        // the options change at once. RESET TO DEFAULTS on a page: its options as the game comes.
        void ChangeRow(MenuPage page, int row, int step, bool wraps);
        void SetRowSteps(MenuPage page, int row, int steps);
        // Sets the slider of a row to the step nearest to mouseX (pixels from the left of the window) along its track.
        void SetRowStepsAt(MenuPage page, int row, float mouseX);
        void ResetOptions(MenuPage page);
        // The tab of a page shown (Graphics, Controls or Gameplay), round past the ends. The tabs of a page in its strip.
        void ChooseTab(MenuPage page, int tab);
        // Chooses a tab as the player does (the arrows, Enter, a click), with the sound of a carousel: lower to the left.
        void SwitchTab(MenuPage page, int tab);
        [[nodiscard]] int GetTab(MenuPage page) const;
        [[nodiscard]] std::span<Rml::Element* const> GetTabElements(MenuPage page) const;
        // Lights and grows each tab of the strip of page by its own motion (see TabMotion): the one under the mouse, and
        // the one chosen when the strip is selected from the keyboard (focus: how lit the strip is, 0..1). reveal: how
        // far the strip has appeared (the mouse is felt only once it has fully).
        void UpdateTabs(MenuPage page, float focus, float reveal, float deltaTime);
        // KEY BINDINGS: the line a place of the window shows now (see ControlOptionRows), -1 for the rule. The selection
        // a line up or down, scrolling the window: false past the first or the last line (the selection leaves the
        // list). A line waits for a key.
        [[nodiscard]] int GetSlotLine(int slot) const;
        [[nodiscard]] bool MoveAmongLines(int slot, int step);
        void SelectSlot(int slot);
        void StartBinding(int slot);
        // The lines of KEY BINDINGS as they are: the names and keys of the actions, the key waiting, the scroll, the words
        // under the list.
        void UpdateBindings(float deltaTime);
        // The options saved, or back as they were saved.
        void SaveOptions();
        void DiscardOptions();

        // The pages of options (Display, Graphics, Audio, Controls, Gameplay, Language) and the dark on the left of the
        // screen.
        std::array<OptionsPageElements, 6> m_optionsPages{};
        Rml::Element* m_optionsShade = nullptr;
        // The tabs of the Graphics, Controls and Gameplay pages and the ones chosen.
        std::array<Rml::Element*, GraphicsTabCount> m_tabs{};
        GraphicsTab m_tab = GraphicsTab::View;
        std::array<Rml::Element*, ControlsTabCount> m_controlsTabs{};
        ControlsTab m_controlsTab = ControlsTab::Mouse;
        std::array<Rml::Element*, GameplayTabCount> m_gameplayTabs{};
        GameplayTab m_gameplayTab = GameplayTab::View;

        // The Controls page: the rows (of the mouse or of the gamepad) and the list of the keys, one of them shown, by the
        // tab; the lines of the list, its scroll (the first entry seen), the rail of the scroll, the words under the list.
        Rml::Element* m_controlsRows = nullptr;
        Rml::Element* m_keyList = nullptr;
        std::array<BindingLineElements, 7> m_bindingLines{};
        Rml::Element* m_scrollThumb = nullptr;
        Rml::Element* m_moreUp = nullptr;
        Rml::Element* m_moreDown = nullptr;
        Rml::Element* m_notice = nullptr;
        int m_bindingScroll = 0;
        float m_wheelLeft = 0.0f;
        // The key chosen on the selected line (0 primary, 1 alternate); the line waiting for a key, and whether it has
        // waited a whole frame (the press that started it is not its key); the seconds left of the shake of a key refused
        // and of the words under the list.
        int m_bindingColumn = 0;
        std::optional<int> m_waitingLine;
        bool m_isWaitingFresh = false;
        float m_takenShake = 0.0f;
        float m_noticeTime = 0.0f;
        bool m_isClickSwallowed = false;

        // GAMEPAD: its letter, and the gamepad it shows.
        GamepadLetter m_gamepadLetter;
        Input::Gamepad m_gamepad;

        // The row whose slider the mouse drags (pressed on its track, not yet let go): it follows the mouse anywhere.
        struct DraggedSlider
        {
            MenuPage page = MenuPage::Display;
            int row = 0;
        };
        std::optional<DraggedSlider> m_draggedSlider;

        // Where the letter is (dp from the top; it slides to the selected row) and how much of it is seen.
        float m_hintTop = 0.0f;
        float m_hintOpacity = 0.0f;
        // How much of the title of the menu under the options is seen (see GetTitleOpacity); the dark behind the options
        // is its opposite.
        float m_titleOpacity = 1.0f;

        GameOptions m_options;
        Platform::DisplayResolutions m_resolutions;
        GameOptions m_savedOptions;
        GraphicsOptions m_defaultGraphics;
        bool m_areOptionsChanged = false;
        bool m_areOptionsToSave = false;

        // How far each tab has gone (0..1) into being under the mouse and into being chosen; its line under the name and
        // the diamonds at the ends of it, found once.
        struct TabMotion
        {
            float hover = 0.0f;
            float chosen = 0.0f;
            Rml::Element* line = nullptr;
            std::array<Rml::Element*, 2> marks{};
        };
        std::unordered_map<const Rml::Element*, TabMotion> m_tabMotions;

        bool m_isClosing = false;
    };
}
