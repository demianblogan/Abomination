#pragma once

#include "UI/MenuScreen.h"

#include <memory>
#include <string>

namespace Abomination::UI
{
    class OptionsMenu;

    // What the player chose in the pause menu.
    enum class PauseMenuChoice
    {
        None,
        Resume,
        RestartLevel,
        MainMenu,
    };

    // The menu of the paused game (Assets/UI/PauseMenu.rml): PAUSED over its items, RESUME, RESTART, SAVE and LOAD (grey
    // until there are saved games), OPTIONS and RETURN TO MAIN MENU apart under them. RESTART and RETURN TO MAIN MENU
    // ask first (the progress in the level is lost), NO selected. The level stands still behind it, blurred
    // and dark (see Renderer::PauseBackdrop). A choice that leaves the menu is remembered until the application takes it
    // (TakeChoice), as in the main menu.
    class PauseMenu final : public MenuScreen
    {
    public:
        // Loads the document into the context, hidden; options is the menu OPTIONS opens (it must outlive this one). If
        // the document cannot be loaded, the menu stays empty and a warning is logged.
        [[nodiscard]] static std::unique_ptr<PauseMenu> Load(Rml::Context& context, const std::string& documentPath,
                                                             OptionsMenu& options);

        // Shown while the game is paused. Showing it starts it over: PAUSED fades in with the dark behind it, then the
        // items appear one by one, quicker than in the main menu (the player is in the middle of a game). Hiding it
        // closes the options too.
        void SetShown(bool isShown);

        // Once per frame while shown, with the real time of the frame: moves the items, acts on a press that is over; the
        // options too while they are open.
        void Update(float deltaTime);

        // Esc: on its own page RESUME (a second Esc goes on with the game, as the first one paused it); on the question NO.
        void GoBack() override;

        // The Menu button of a gamepad, which paused the game: the game goes on from any page. With options changed and not
        // saved they are asked about first.
        void Resume();

        // How far the dark behind the menu has come, 0..1: it comes in over DarkeningDuration after the menu is shown.
        [[nodiscard]] float GetDarkening() const noexcept;

        // The item chosen since the last call, once; None if nothing was.
        [[nodiscard]] PauseMenuChoice TakeChoice();

    private:
        explicit PauseMenu(OptionsMenu& options);

        // Acts on an item whose press is over: a choice for the application.
        void Act(int itemIndex) override;
        // PAUSED with the dark behind it, and as much as the options leave of it (their pages have titles of their own).
        void UpdatePage(float deltaTime) override;

        OptionsMenu& m_options;
        Rml::Element* m_title = nullptr;
        Rml::Element* m_questionText = nullptr;
        // What YES of the question chooses, and whether it has been given (the menu takes no more presses then).
        PauseMenuChoice m_askedChoice = PauseMenuChoice::None;
        bool m_isAnswered = false;
        // Seconds since the menu was shown (only up to the end of the darkening).
        float m_timeShown = 0.0f;
        PauseMenuChoice m_choice = PauseMenuChoice::None;
    };
}
