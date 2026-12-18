#include "UI/MainMenu.h"

#include "Core/Logging/Log.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>
#include <glm/common.hpp>

#include <algorithm>
#include <format>
#include <string_view>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // What an item does when its press is over.
        enum class ItemAction
        {
            // Not available yet: grey, ignores the mouse.
            None,
            OpenPlay,
            OpenCredits,
            Back,
            NewGame,
            Quit,
        };

        // The items of the document (their ids), the page each is on, and what it does.
        struct MenuItem
        {
            std::string_view id;
            MenuPage page;
            ItemAction action;
        };

        constexpr MenuItem MenuItems[] = {
            {"play", MenuPage::Main, ItemAction::OpenPlay},
            // Options come in the next steps of the menu; achievements later.
            {"options", MenuPage::Main, ItemAction::None},
            {"achievements", MenuPage::Main, ItemAction::None},
            {"credits", MenuPage::Main, ItemAction::OpenCredits},
            {"quit", MenuPage::Main, ItemAction::Quit},
            {"new-game", MenuPage::Play, ItemAction::NewGame},
            // Grey until there are saved games.
            {"continue", MenuPage::Play, ItemAction::None},
            {"load-game", MenuPage::Play, ItemAction::None},
            {"select-level", MenuPage::Play, ItemAction::None},
            {"back", MenuPage::Play, ItemAction::Back},
            {"credits-back", MenuPage::Credits, ItemAction::Back},
        };
        static_assert(std::size(MenuItems) == 11);

        // The colors of an item: at rest, under the mouse, and grey (not available).
        constexpr glm::vec4 RestColor{0.784f, 0.761f, 0.706f, 1.0f};
        constexpr glm::vec4 LitColor{1.0f, 1.0f, 1.0f, 1.0f};
        constexpr glm::vec4 GreyColor{0.431f, 0.424f, 0.400f, 1.0f};

        // How fast the light of an item rises under the mouse and falls after it (seconds for the whole way).
        constexpr float HoverInDuration = 0.12f;
        constexpr float HoverOutDuration = 0.25f;

        // How much an item grows under the mouse, and at the top of its pulse.
        constexpr float HoverGrowth = 0.06f;
        constexpr float PulseGrowth = 0.08f;

        bool IsAvailable(const MenuItem& item)
        {
            return item.action != ItemAction::None;
        }

        // The place of an item among the items of its page, from 0 at the top.
        int FindPlaceOnPage(int itemIndex)
        {
            int place = 0;
            for (int index = 0; index < itemIndex; ++index)
                if (MenuItems[index].page == MenuItems[itemIndex].page)
                    ++place;
            return place;
        }
    }

    std::unique_ptr<MainMenu> MainMenu::Load(Rml::Context& context, const std::string& documentPath)
    {
        // The constructor is private, so not std::make_unique.
        std::unique_ptr<MainMenu> menu(new MainMenu());
        menu->m_document = context.LoadDocument(documentPath);
        if (menu->m_document == nullptr)
        {
            Core::Log::Write(Core::LogCategory::UI, Core::LogLevel::Warning, "Main menu not loaded: {}", documentPath);
            return menu;
        }

        menu->m_pages = {menu->m_document->GetElementById("main-page"), menu->m_document->GetElementById("play-page"),
                         menu->m_document->GetElementById("credits-page")};
        menu->m_creditsLetter = menu->m_document->GetElementById("credits-letter");

        // Every available item reports its clicks to the menu. A click is the press and the release of the button over
        // the same element, as in any interface. The others are grey and let the mouse through (see MainMenu.rcss).
        for (int index = 0; index < ItemCount; ++index)
        {
            const MenuItem& item = MenuItems[index];
            Rml::Element* element = menu->m_document->GetElementById(Rml::String(item.id));
            menu->m_elements[static_cast<std::size_t>(index)] = element;
            if (element == nullptr)
                continue;
            element->SetClass("grey", !IsAvailable(item));
            if (IsAvailable(item))
                element->AddEventListener(Rml::EventId::Click, menu.get());
        }
        return menu;
    }

    MainMenu::~MainMenu()
    {
        // The document is destroyed by RmlUi itself when it shuts down (GameUI::Destroy); by then the listener is gone,
        // and a document never calls a listener while it is being destroyed. So nothing is removed here.
    }

    void MainMenu::SetShown(bool isShown)
    {
        if (isShown && !m_isShown)
        {
            m_motion.Start();
            m_hovers.fill(0.0f);
            m_wereHovered.fill(false);
            m_selected.reset();
            m_selectionPage = MenuPage::Main;
            m_choice = MainMenuChoice::None;
            Update(0.0f);
        }
        m_isShown = isShown;
        if (m_document != nullptr)
            UI::SetShown(*m_document, isShown);
    }

    void MainMenu::Update(float deltaTime)
    {
        if (!m_isShown || m_document == nullptr)
            return;

        m_motion.Update(deltaTime);
        if (const std::optional<int> pressed = m_motion.TakePressed())
        {
            // The press is of a place on the page; the item is the one in that place.
            for (int index = 0; index < ItemCount; ++index)
                if (MenuItems[index].page == m_motion.GetPage() && FindPlaceOnPage(index) == *pressed)
                    Act(index);
        }

        const MenuPage page = m_motion.GetPage();
        for (std::size_t index = 0; index < m_pages.size(); ++index)
            SetProperty(m_pages[index], "display", static_cast<std::size_t>(page) == index ? "block" : "none");

        // A new page: nothing selected, but BACK on the Credits (its only item).
        if (page != m_selectionPage)
        {
            m_selectionPage = page;
            m_wereHovered.fill(false);
            Select(page == MenuPage::Credits ? std::optional<int>(ItemCount - 1) : std::nullopt, false);
        }
        if (page == MenuPage::Credits)
            SetOpacity(m_creditsLetter, m_motion.GetReveal(0));

        for (int index = 0; index < ItemCount; ++index)
        {
            const auto slot = static_cast<std::size_t>(index);
            Rml::Element* element = m_elements[slot];
            const MenuItem& item = MenuItems[index];
            const bool isOnPage = item.page == m_motion.GetPage();
            if (element == nullptr || !isOnPage)
            {
                m_hovers[slot] = 0.0f;
                continue;
            }

            // The mouse selects an item when it comes onto it (once it has fully appeared), and lets go of an item it
            // selected when it leaves it.
            const int place = FindPlaceOnPage(index);
            const float reveal = m_motion.GetReveal(place);
            const bool isHovered = IsAvailable(item) && reveal >= 1.0f && element->IsPseudoClassSet("hover");
            if (isHovered && !m_wereHovered[slot] && m_motion.CanPress())
                Select(index, true);
            else if (!isHovered && m_wereHovered[slot] && m_selected == index && m_isSelectedByMouse)
                Select(std::nullopt, true);
            m_wereHovered[slot] = isHovered;

            // The selected item is lit, but not while the page changes; the light rises faster than it falls.
            const bool isLit = m_selected == index && reveal >= 1.0f &&
                               (m_motion.CanPress() || m_motion.GetPulse(place) > 0.0f);
            const float step = isLit ? deltaTime / HoverInDuration : -deltaTime / HoverOutDuration;
            m_hovers[slot] = std::clamp(m_hovers[slot] + step, 0.0f, 1.0f);

            const float hover = m_hovers[slot];
            const float scale = 1.0f + HoverGrowth * hover + PulseGrowth * m_motion.GetPulse(place);
            const glm::vec4 color = IsAvailable(item) ? glm::mix(RestColor, LitColor, hover) : GreyColor;
            SetOpacity(element, reveal);
            SetProperty(element, "transform", std::format("scale({:.3f})", scale));
            SetProperty(element, "color", ToRCSSColor(color));
        }
    }

    void MainMenu::MoveSelection(int step)
    {
        if (!m_isShown || !m_motion.CanPress())
            return;

        // The available items of the page, from the top.
        std::vector<int> items;
        for (int index = 0; index < ItemCount; ++index)
            if (MenuItems[index].page == m_motion.GetPage() && IsAvailable(MenuItems[index]))
                items.push_back(index);
        if (items.empty())
            return;

        // From nothing selected: the first item down, the last up. Otherwise the next one round.
        const auto count = static_cast<int>(items.size());
        int position = step > 0 ? 0 : count - 1;
        if (m_selected.has_value())
            if (const auto found = std::ranges::find(items, *m_selected); found != items.end())
                position = (static_cast<int>(found - items.begin()) + step % count + count) % count;
        Select(items[static_cast<std::size_t>(position)], false);
    }

    void MainMenu::PressSelected()
    {
        if (!m_isShown || !m_selected.has_value() || MenuItems[*m_selected].page != m_motion.GetPage())
            return;
        const int place = FindPlaceOnPage(*m_selected);
        if (m_motion.GetReveal(place) >= 1.0f)
            m_motion.Press(place);
    }

    void MainMenu::GoBack()
    {
        if (m_isShown && m_motion.GetPage() != MenuPage::Main && m_motion.CanPress())
            m_motion.GoTo(MenuPage::Main);
    }

    void MainMenu::Select(std::optional<int> itemIndex, bool isByMouse)
    {
        m_selected = itemIndex;
        m_isSelectedByMouse = isByMouse;
    }

    MainMenuChoice MainMenu::TakeChoice()
    {
        return std::exchange(m_choice, MainMenuChoice::None);
    }

    std::vector<MenuFog> MainMenu::GetFogs()
    {
        std::vector<MenuFog> fogs;
        if (!m_isShown)
            return fogs;
        for (int index = 0; index < ItemCount; ++index)
        {
            const auto slot = static_cast<std::size_t>(index);
            Rml::Element* element = m_elements[slot];
            if (element == nullptr || m_hovers[slot] <= 0.0f || MenuItems[index].page != m_motion.GetPage())
                continue;

            // The border box of the item: where it is laid out (its scale is drawn over that, and is small).
            const Rml::Vector2f offset = element->GetAbsoluteOffset(Rml::BoxArea::Border);
            const Rml::Vector2f size = element->GetBox().GetSize(Rml::BoxArea::Border);
            fogs.push_back({
                .rect = {offset.x, offset.y, size.x, size.y},
                .strength = m_hovers[slot] * m_motion.GetReveal(FindPlaceOnPage(index)),
                .seed = static_cast<float>(index) * 7.31f,
            });
        }
        return fogs;
    }

    void MainMenu::ProcessEvent(Rml::Event& event)
    {
        const Rml::String& id = event.GetCurrentElement()->GetId();
        for (int index = 0; index < ItemCount; ++index)
        {
            const MenuItem& item = MenuItems[index];
            const int place = FindPlaceOnPage(index);
            if (id == item.id && item.page == m_motion.GetPage() && m_motion.GetReveal(place) >= 1.0f &&
                m_motion.CanPress())
            {
                Select(index, true);
                m_motion.Press(place);
            }
        }
    }

    void MainMenu::Act(int itemIndex)
    {
        switch (MenuItems[itemIndex].action)
        {
            case ItemAction::OpenPlay:
                m_motion.GoTo(MenuPage::Play);
                break;
            case ItemAction::OpenCredits:
                m_motion.GoTo(MenuPage::Credits);
                break;
            case ItemAction::Back:
                m_motion.GoTo(MenuPage::Main);
                break;
            case ItemAction::NewGame:
                m_choice = MainMenuChoice::NewGame;
                break;
            case ItemAction::Quit:
                m_choice = MainMenuChoice::Quit;
                break;
            case ItemAction::None:
                break;
        }
    }
}
