#include "UI/PauseMenu.h"

#include "UI/OptionsMenu.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>

#include <algorithm>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // The items of the document (see MenuScreen), all on one page; SAVE and LOAD are grey until there are saved games.
        constexpr MenuItemInfo MenuItems[] = {
            {"resume", MenuPage::Pause},
            {"restart-level", MenuPage::Pause},
            {"save", MenuPage::Pause, false},
            {"load", MenuPage::Pause, false},
            {"pause-options", MenuPage::Pause},
            {"main-menu", MenuPage::Pause},
        };

        // The page and the id of its element in the document. While the options are open the menu is on a page with no
        // items (MenuPage::None).
        constexpr std::pair<MenuPage, std::string_view> Pages[] = {
            {MenuPage::Pause, "pause-page"},
        };

        // The dark comes in over this time after the game is paused, PAUSED with it; the items begin to appear a little
        // later, one by one.
        constexpr float DarkeningDuration = 0.2f;
        constexpr float FirstDelay = 0.15f;
    }

    PauseMenu::PauseMenu(OptionsMenu& options)
        : m_options(options)
    {
    }

    std::unique_ptr<PauseMenu> PauseMenu::Load(Rml::Context& context, const std::string& documentPath,
                                               OptionsMenu& options)
    {
        // The constructor is private, so not std::make_unique.
        std::unique_ptr<PauseMenu> menu(new PauseMenu(options));
        if (menu->LoadDocument(context, documentPath, MenuItems, Pages))
            menu->m_title = menu->m_document->GetElementById("pause-title");
        return menu;
    }

    void PauseMenu::SetShown(bool isShown)
    {
        if (isShown && !IsShown())
        {
            Show(MenuPage::Pause, FirstDelay);
            m_timeShown = 0.0f;
            m_choice = PauseMenuChoice::None;
            Update(0.0f);
        }
        else if (!isShown)
        {
            Hide();
            m_options.Close();
        }
    }

    void PauseMenu::Update(float deltaTime)
    {
        if (!IsShown())
            return;
        m_timeShown = std::min(m_timeShown + deltaTime, DarkeningDuration);
        UpdateItems(deltaTime);
        if (!m_options.IsShown())
            return;

        // The options over the menu: when they close, its page comes back as they fade out.
        m_options.Update(deltaTime);
        if (m_options.TakeClosing())
            m_motion.GoTo(MenuPage::Pause);
    }

    void PauseMenu::GoBack()
    {
        if (IsShown() && m_motion.GetPage() == MenuPage::Pause && m_motion.CanPress())
            m_choice = PauseMenuChoice::Resume;
    }

    float PauseMenu::GetDarkening() const noexcept
    {
        // Smoothstep: the dark eases in and settles, like the fades between the screens.
        const float t = std::clamp(m_timeShown / DarkeningDuration, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    PauseMenuChoice PauseMenu::TakeChoice()
    {
        return std::exchange(m_choice, PauseMenuChoice::None);
    }

    void PauseMenu::UpdatePage(float /*deltaTime*/)
    {
        // The pages of the options have titles of their own: PAUSED gives way to them, as the title of the main menu does.
        SetOpacity(m_title, GetDarkening() * m_options.GetTitleOpacity());
    }

    void PauseMenu::Act(int itemIndex)
    {
        const std::string_view id = GetItem(itemIndex).id;
        if (id == "resume")
            m_choice = PauseMenuChoice::Resume;
        else if (id == "restart-level")
            m_choice = PauseMenuChoice::RestartLevel;
        else if (id == "main-menu")
            m_choice = PauseMenuChoice::MainMenu;
        else if (id == "pause-options")
        {
            // The items of the menu fade out, and the options appear as soon as they have.
            m_motion.GoTo(MenuPage::None);
            m_options.Open(MenuMotion::LeaveDuration);
        }
    }
}
