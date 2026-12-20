#pragma once

#include "UI/MenuScreen.h"

#include <memory>
#include <string>

namespace Abomination::UI
{
    class OptionsMenu;

    // What the player chose in the main menu.
    enum class MainMenuChoice
    {
        None,
        NewGame,
        Quit,
    };

    // The main menu of the game interface (Assets/UI/MainMenu.rml): its pages (see MenuPage), PLAY and CREDITS opening the
    // others, OPTIONS opening the options over it (see OptionsMenu): its items fade out, and come back when the options
    // close. Items not available yet are grey. A choice that leaves the menu is remembered until the application takes it
    // (TakeChoice): the menu only tells what was chosen and the application decides what happens.
    class MainMenu final : public MenuScreen
    {
    public:
        // Loads the document into the context, hidden; options is the menu OPTIONS opens (it must outlive this one). If
        // the document cannot be loaded, the menu stays empty and a warning is logged.
        [[nodiscard]] static std::unique_ptr<MainMenu> Load(Rml::Context& context, const std::string& documentPath,
                                                            OptionsMenu& options);

        // Shown on the main menu screen; it takes the mouse only while it is shown. Showing it starts it over: the first
        // page, its items appearing after a while. Hiding it closes the options too.
        void SetShown(bool isShown);

        // Once per frame while shown, with the real time of the frame: moves the items, acts on a press that is over; the
        // options too while they are open.
        void Update(float deltaTime);

        // Esc: back to the first page.
        void GoBack() override;

        // How much of the title of the menu is seen, 0..1: the pages of the options have a title of their own.
        [[nodiscard]] float GetTitleOpacity() const noexcept;

        // The item chosen since the last call, once; None if nothing was.
        [[nodiscard]] MainMenuChoice TakeChoice();

    private:
        explicit MainMenu(OptionsMenu& options);

        // Acts on an item whose press is over: a page, the options, or a choice for the application.
        void Act(int itemIndex) override;
        [[nodiscard]] std::optional<int> FindFirstSelected(MenuPage page) const override;
        // The letter of the Credits appears with BACK under it.
        void UpdatePage(float deltaTime) override;

        OptionsMenu& m_options;
        Rml::Element* m_creditsLetter = nullptr;
        MainMenuChoice m_choice = MainMenuChoice::None;
    };
}
