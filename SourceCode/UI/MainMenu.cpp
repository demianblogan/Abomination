#include "UI/MainMenu.h"

#include "Core/Version.h"
#include "UI/OptionsMenu.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>

#include <format>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // The items of the document (see MenuScreen), the page each is on; ACHIEVEMENTS comes later, CONTINUE, LOAD GAME
        // and SELECT LEVEL are grey until there are saved games.
        constexpr MenuItemInfo MenuItems[] = {
            {"play", MenuPage::Main},
            {"options", MenuPage::Main},
            {"achievements", MenuPage::Main, false},
            {"credits", MenuPage::Main},
            {"quit", MenuPage::Main},
            {"new-game", MenuPage::Play},
            {"continue", MenuPage::Play, false},
            {"load-game", MenuPage::Play, false},
            {"select-level", MenuPage::Play, false},
            {"back", MenuPage::Play},
            {"credits-back", MenuPage::Credits},
        };

        // The pages and the ids of their elements in the document. While the options are open the menu is on a page with
        // no items (MenuPage::None).
        constexpr std::pair<MenuPage, std::string_view> Pages[] = {
            {MenuPage::Main, "main-page"},
            {MenuPage::Play, "play-page"},
            {MenuPage::Credits, "credits-page"},
        };
    }

    MainMenu::MainMenu(OptionsMenu& options)
        : m_options(options)
    {
    }

    std::unique_ptr<MainMenu> MainMenu::Load(Rml::Context& context, const std::string& documentPath, OptionsMenu& options)
    {
        // The constructor is private, so not std::make_unique.
        std::unique_ptr<MainMenu> menu(new MainMenu(options));
        if (!menu->LoadDocument(context, documentPath, MenuItems, Pages))
            return menu;

        menu->m_creditsLetter = menu->m_document->GetElementById("credits-letter");
        // The version without its patch number (the major and the minor are what a player tells apart): "v0.5".
        if (Rml::Element* version = menu->m_document->GetElementById("version"))
        {
            const Core::Version gameVersion = Core::GetGameVersion();
            version->SetInnerRML(std::format("v{}.{}", gameVersion.major, gameVersion.minor));
        }
        return menu;
    }

    void MainMenu::SetShown(bool isShown)
    {
        if (isShown && !IsShown())
        {
            Show(MenuPage::Main, MenuMotion::FirstDelay);
            m_choice = MainMenuChoice::None;
            Update(0.0f);
        }
        else if (!isShown)
        {
            Hide();
            m_options.Close();
        }
    }

    void MainMenu::Update(float deltaTime)
    {
        if (!IsShown())
            return;
        UpdateItems(deltaTime);
        if (!m_options.IsShown())
            return;

        // The options over the menu: when they close, the first page comes back as they fade out.
        m_options.Update(deltaTime);
        if (m_options.TakeClosing())
            m_motion.GoTo(MenuPage::Main);
    }

    void MainMenu::GoBack()
    {
        const MenuPage page = m_motion.GetPage();
        if (IsShown() && page != MenuPage::Main && page != MenuPage::None && m_motion.CanPress())
        {
            QueueSound(MenuSound::Back);
            m_motion.GoTo(MenuPage::Main);
        }
    }

    float MainMenu::GetTitleOpacity() const noexcept
    {
        return m_options.GetTitleOpacity();
    }

    MainMenuChoice MainMenu::TakeChoice()
    {
        return std::exchange(m_choice, MainMenuChoice::None);
    }

    std::optional<int> MainMenu::FindFirstSelected(MenuPage page) const
    {
        // BACK on the Credits: its only item.
        if (page == MenuPage::Credits)
            return FindItem("credits-back");
        return std::nullopt;
    }

    void MainMenu::UpdatePage(float /*deltaTime*/)
    {
        if (m_motion.GetPage() == MenuPage::Credits)
            SetOpacity(m_creditsLetter, m_motion.GetReveal(0));
    }

    void MainMenu::Act(int itemIndex)
    {
        const std::string_view id = GetItem(itemIndex).id;
        if (id == "play")
            m_motion.GoTo(MenuPage::Play);
        else if (id == "credits")
            m_motion.GoTo(MenuPage::Credits);
        else if (id == "back" || id == "credits-back")
            m_motion.GoTo(MenuPage::Main);
        else if (id == "options")
        {
            // The items of the menu fade out, and the options appear as soon as they have.
            m_motion.GoTo(MenuPage::None);
            m_options.Open(MenuMotion::LeaveDuration);
        }
        else if (id == "new-game")
            m_choice = MainMenuChoice::NewGame;
        else if (id == "quit")
            m_choice = MainMenuChoice::Quit;
    }
}
