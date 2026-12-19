#include "UI/MainMenu.h"

#include "Core/Logging/Log.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>
#include <glm/common.hpp>

#include <algorithm>
#include <cmath>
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
            OpenOptions,
            OpenDisplay,
            OpenGraphics,
            OpenAudio,
            // To the page above (see MainMenu::GetParentPage).
            Back,
            NewGame,
            Quit,
            // A row of options: changed at once, without a pulse (see MainMenu::ChangeRow).
            Setting,
            // The strip of the tabs of the Graphics page: a tab chosen at once, without a pulse.
            Tabs,
            // The options saved; back as the game comes (not saved yet).
            Save,
            Reset,
            // The answers to SAVE THE CHANGES?: saved, or back as they were; either way off the page.
            SaveAndLeave,
            DiscardAndLeave,
        };

        // The items of the document (their ids), the page each is on, and what it does.
        struct MenuItem
        {
            std::string_view id;
            MenuPage page;
            ItemAction action;
            // A row of options: its number on the page (see DisplayOptionRows); -1 for every other item.
            int row = -1;
        };

        constexpr MenuItem MenuItems[] = {
            {"play", MenuPage::Main, ItemAction::OpenPlay},
            // Achievements come later.
            {"options", MenuPage::Main, ItemAction::OpenOptions},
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
            // The sections of the options come one by one, in the next steps of the menu.
            {"options-display", MenuPage::Options, ItemAction::OpenDisplay},
            {"options-graphics", MenuPage::Options, ItemAction::OpenGraphics},
            {"options-audio", MenuPage::Options, ItemAction::OpenAudio},
            {"options-controls", MenuPage::Options, ItemAction::None},
            {"options-gameplay", MenuPage::Options, ItemAction::None},
            {"options-language", MenuPage::Options, ItemAction::None},
            {"options-back", MenuPage::Options, ItemAction::Back},
            {"display-row-0", MenuPage::Display, ItemAction::Setting, 0},
            {"display-row-1", MenuPage::Display, ItemAction::Setting, 1},
            {"display-row-2", MenuPage::Display, ItemAction::Setting, 2},
            {"display-row-3", MenuPage::Display, ItemAction::Setting, 3},
            {"display-row-4", MenuPage::Display, ItemAction::Setting, 4},
            {"display-row-5", MenuPage::Display, ItemAction::Setting, 5},
            {"display-save", MenuPage::Display, ItemAction::Save},
            {"display-reset", MenuPage::Display, ItemAction::Reset},
            {"display-back", MenuPage::Display, ItemAction::Back},
            {"warning-yes", MenuPage::SaveWarning, ItemAction::SaveAndLeave},
            {"warning-no", MenuPage::SaveWarning, ItemAction::DiscardAndLeave},
            {"graphics-tabs", MenuPage::Graphics, ItemAction::Tabs},
            {"graphics-row-0", MenuPage::Graphics, ItemAction::Setting, 0},
            {"graphics-row-1", MenuPage::Graphics, ItemAction::Setting, 1},
            {"graphics-row-2", MenuPage::Graphics, ItemAction::Setting, 2},
            {"graphics-row-3", MenuPage::Graphics, ItemAction::Setting, 3},
            {"graphics-row-4", MenuPage::Graphics, ItemAction::Setting, 4},
            {"graphics-row-5", MenuPage::Graphics, ItemAction::Setting, 5},
            {"graphics-save", MenuPage::Graphics, ItemAction::Save},
            {"graphics-reset", MenuPage::Graphics, ItemAction::Reset},
            {"graphics-back", MenuPage::Graphics, ItemAction::Back},
            {"audio-row-0", MenuPage::Audio, ItemAction::Setting, 0},
            {"audio-row-1", MenuPage::Audio, ItemAction::Setting, 1},
            {"audio-row-2", MenuPage::Audio, ItemAction::Setting, 2},
            {"audio-row-3", MenuPage::Audio, ItemAction::Setting, 3},
            {"audio-row-4", MenuPage::Audio, ItemAction::Setting, 4},
            {"audio-row-5", MenuPage::Audio, ItemAction::Setting, 5},
            {"audio-row-6", MenuPage::Audio, ItemAction::Setting, 6},
            {"audio-save", MenuPage::Audio, ItemAction::Save},
            {"audio-reset", MenuPage::Audio, ItemAction::Reset},
            {"audio-back", MenuPage::Audio, ItemAction::Back},
        };
        static_assert(std::size(MenuItems) == 49);
        static_assert(DisplayRowCount == 6 && MaxGraphicsRowCount == 6 && AudioRowCount == 7);

        // The pages of options, each with a page of its own in the document.
        constexpr MenuPage OptionsPages[] = {MenuPage::Display, MenuPage::Graphics, MenuPage::Audio};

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

        // The rows of options: where the first one is on the Display and on the Graphics page (under its tabs) and how
        // far apart they are (dp, see MainMenu.rcss), and where the letter of the hint stands beside the selected one (its
        // top, that far above the row; on the Graphics page never higher than under the strip of the tabs).
        constexpr float DisplayFirstRowTop = 240.0f;
        constexpr float GraphicsFirstRowTop = 260.0f;
        constexpr float RowSpacing = 60.0f;
        constexpr float HintAboveRow = 100.0f;
        constexpr float GraphicsHintTop = 230.0f;

        // How fast the letter slides to another row (the share of the way left it goes in a second, roughly), and how
        // long it takes to come and go; how long the title of the menu takes to give way to the title of a page.
        constexpr float HintSlideSpeed = 14.0f;
        constexpr float HintFadeDuration = 0.15f;
        constexpr float TitleFadeDuration = 0.25f;

        // When the value of a row moves, the arrow of its way kicks outwards and flashes: how long, and how far at most
        // (dp).
        constexpr float ArrowKickDuration = 0.18f;
        constexpr float ArrowKickDistance = 8.0f;

        // The transform of an arrow kicked: out along its way by sin(pi * share of the kick gone), so it leaves and comes
        // back smoothly. The left arrow is the right one turned around (see MainMenu.rcss), so it keeps its turn.
        std::string GetArrowTransform(float kickLeft, bool isDecrease)
        {
            const float gone = 1.0f - kickLeft / ArrowKickDuration;
            const float distance = ArrowKickDistance * std::sin(3.14159265f * std::clamp(gone, 0.0f, 1.0f));
            if (isDecrease)
                return std::format("translateX({:.2f}dp) rotate(180deg)", -distance);
            return std::format("translateX({:.2f}dp)", distance);
        }

        // The pages of options, with a title of their own instead of the title of the menu.
        bool IsOptionsPage(MenuPage page)
        {
            return page == MenuPage::Display || page == MenuPage::Graphics || page == MenuPage::Audio ||
                   page == MenuPage::SaveWarning;
        }

        // The place of the last item of a page (BACK on the pages of options).
        int FindLastPlace(MenuPage page)
        {
            int count = 0;
            for (const MenuItem& item : MenuItems)
                if (item.page == page)
                    ++count;
            return count - 1;
        }

        // The index of an item by its id (it is there: the ids are the menu's own).
        int FindItem(std::string_view id)
        {
            for (int index = 0; index < static_cast<int>(std::size(MenuItems)); ++index)
                if (MenuItems[index].id == id)
                    return index;
            return 0;
        }

        // Moves value towards target by at most step.
        float MoveTowards(float value, float target, float step)
        {
            return value < target ? std::min(value + step, target) : std::max(value - step, target);
        }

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

        Rml::ElementDocument& document = *menu->m_document;
        // In the order of MenuPage.
        menu->m_pages = {document.GetElementById("main-page"),    document.GetElementById("play-page"),
                         document.GetElementById("credits-page"), document.GetElementById("options-page"),
                         document.GetElementById("display-page"), document.GetElementById("warning-page"),
                         document.GetElementById("graphics-page"), document.GetElementById("audio-page")};
        menu->m_creditsLetter = document.GetElementById("credits-letter");
        menu->m_optionsShade = document.GetElementById("options-shade");
        menu->m_warningShade = document.GetElementById("warning-shade");
        for (int tab = 0; tab < GraphicsTabCount; ++tab)
            menu->m_tabs[static_cast<std::size_t>(tab)] = document.GetElementById(std::format("graphics-tab-{}", tab));

        // The parts of both pages of options, by the ids that begin with the name of the page ("display-hint"); the parts
        // of every row found by their classes inside it (see MainMenu.rml).
        for (const MenuPage page : OptionsPages)
        {
            const std::string_view name = page == MenuPage::Display    ? "display"
                                          : page == MenuPage::Graphics ? "graphics"
                                                                       : "audio";
            OptionsPageElements& elements = *menu->FindOptionsPage(page);
            elements.hint = document.GetElementById(std::format("{}-hint", name));
            elements.hintTitle = document.GetElementById(std::format("{}-hint-title", name));
            elements.hintText = document.GetElementById(std::format("{}-hint-text", name));
            elements.title = document.GetElementById(std::format("{}-title", name));
            for (int row = 0; row < MaxRowCount; ++row)
            {
                Rml::Element* element = document.GetElementById(std::format("{}-row-{}", name, row));
                if (element == nullptr)
                    continue;
                RowElements& parts = elements.rows[static_cast<std::size_t>(row)];
                parts.name = element->QuerySelector(".name");
                parts.text = element->QuerySelector(".text");
                parts.bar = element->QuerySelector(".bar");
                parts.decrease = element->QuerySelector(".decrease");
                parts.increase = element->QuerySelector(".increase");
                Rml::ElementList steps;
                element->GetElementsByClassName(steps, "step");
                for (std::size_t step = 0; step < parts.steps.size() && step < steps.size(); ++step)
                    parts.steps[step] = steps[step];
            }
        }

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
            m_titleOpacity = 1.0f;
            m_hintOpacity = 0.0f;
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
        {
            const bool isKept = m_isPageKept && index == static_cast<std::size_t>(m_warnedPage);
            SetProperty(m_pages[index], "display", static_cast<std::size_t>(page) == index || isKept ? "block" : "none");
        }

        // A new page: nothing selected, but BACK on the Credits (its only item).
        if (page != m_selectionPage)
        {
            m_selectionPage = page;
            m_wereHovered.fill(false);
            // BACK on the Credits (its only item); NO on the warning, so a quick Enter loses nothing.
            std::optional<int> first;
            if (page == MenuPage::Credits)
                first = FindItem("credits-back");
            else if (page == MenuPage::SaveWarning)
                first = FindItem("warning-no");
            Select(first, false);
        }
        if (page == MenuPage::Credits)
            SetOpacity(m_creditsLetter, m_motion.GetReveal(0));

        for (int index = 0; index < ItemCount; ++index)
        {
            const auto slot = static_cast<std::size_t>(index);
            Rml::Element* element = m_elements[slot];
            const MenuItem& item = MenuItems[index];
            const bool isOnPage = item.page == m_motion.GetPage();
            if (element != nullptr)
                element->SetClass("grey", !IsItemAvailable(index));
            if (element == nullptr || !isOnPage)
            {
                m_hovers[slot] = 0.0f;
                // The page of options under the warning: seen, still.
                if (element != nullptr && m_isPageKept && item.page == m_warnedPage)
                    SetOpacity(element, 1.0f);
                continue;
            }

            // The mouse selects an item when it comes onto it (once it has fully appeared), and lets go of an item it
            // selected when it leaves it.
            const int place = FindPlaceOnPage(index);
            const float reveal = m_motion.GetReveal(place);
            const bool isHovered = IsItemAvailable(index) && reveal >= 1.0f && element->IsPseudoClassSet("hover");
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
            // A row that cannot be changed now (the FPS limit with V-Sync) is grey, but can be selected for its hint.
            const bool isDisabledRow = item.row >= 0 && DescribeRow(item.page, item.row).isDisabled;
            const glm::vec4 color =
                IsItemAvailable(index) && !isDisabledRow ? glm::mix(RestColor, LitColor, hover) : GreyColor;
            // Back from the warning the page of options is seen at once, not appearing anew.
            SetOpacity(element, m_isPageKept ? 1.0f : reveal);
            // A row of options grows by its name alone: its carousel stays where it is. The strip of the tabs by the tab
            // chosen alone.
            Rml::Element* growing = element;
            if (item.row >= 0)
                growing = FindOptionsPage(item.page)->rows[static_cast<std::size_t>(item.row)].name;
            else if (item.action == ItemAction::Tabs)
            {
                growing = m_tabs[static_cast<std::size_t>(m_tab)];
                for (Rml::Element* tab : m_tabs)
                    if (tab != growing)
                        SetProperty(tab, "transform", "scale(1.000)");
            }
            SetProperty(growing, "transform", std::format("scale({:.3f})", scale));
            SetProperty(element, "color", ToRCSSColor(color));
            element->SetClass("selected", m_selected == index);
        }

        UpdateOptions(deltaTime);
    }

    void MainMenu::UpdateOptions(float deltaTime)
    {
        const MenuPage page = m_motion.GetPage();

        // The title of the menu gives way to the title of a page of options (and the dark comes in its place), already
        // while the page before fades out; between two pages of options it stays away.
        const bool isOptionsPageNext = IsOptionsPage(m_motion.GetNextPage().value_or(page));
        m_titleOpacity = MoveTowards(m_titleOpacity, isOptionsPageNext ? 0.0f : 1.0f, deltaTime / TitleFadeDuration);
        SetOpacity(m_optionsShade, 1.0f - m_titleOpacity);

        // The warning comes in with its first item (YES), darkening everything under it, and goes out with it.
        const float warningReveal = page == MenuPage::SaveWarning ? m_motion.GetReveal(0) : 0.0f;
        SetOpacity(m_warningShade, warningReveal);
        SetOpacity(m_pages[static_cast<std::size_t>(MenuPage::SaveWarning)], warningReveal);

        // The page of options is kept from when it gives way to the warning (it does not fade out under it) until it has
        // fully appeared again after it, or another page comes. Leaving for the sections of the options, it fades out
        // with the warning.
        if (page == MenuPage::SaveWarning || m_motion.GetNextPage() == MenuPage::SaveWarning)
            m_isPageKept = true;
        else if (page != m_warnedPage || m_motion.GetReveal(FindLastPlace(page)) >= 1.0f)
            m_isPageKept = false;
        const bool isLeavingWarning = page == MenuPage::SaveWarning && m_motion.GetNextPage() == MenuPage::Options;
        for (const MenuPage optionsPage : OptionsPages)
        {
            const bool isFading = isLeavingWarning && optionsPage == m_warnedPage;
            SetOpacity(m_pages[static_cast<std::size_t>(optionsPage)], isFading ? warningReveal : 1.0f);
        }

        // The hints of the pages not shown are away.
        OptionsPageElements* shown = FindOptionsPage(page);
        for (const MenuPage optionsPage : OptionsPages)
            if (optionsPage != page)
                SetOpacity(FindOptionsPage(optionsPage)->hint, 0.0f);
        if (shown == nullptr)
        {
            m_hintOpacity = 0.0f;
            return;
        }
        SetOpacity(shown->title, m_isPageKept ? 1.0f : m_motion.GetReveal(0));

        // The tab chosen is lit, the others dim (see MainMenu.rcss).
        if (page == MenuPage::Graphics)
            for (int tab = 0; tab < GraphicsTabCount; ++tab)
                if (Rml::Element* element = m_tabs[static_cast<std::size_t>(tab)])
                    element->SetClass("on", tab == static_cast<int>(m_tab));

        // Every row shows its value: a word, or the bar of diamonds; an arrow is dim where the value can go no further.
        // On the Graphics page every row has the name of its row of the tab chosen, and the rows the tab does not use
        // are taken away.
        for (int row = 0; row < MaxRowCount; ++row)
        {
            RowElements& parts = shown->rows[static_cast<std::size_t>(row)];
            if (page == MenuPage::Graphics)
            {
                const bool isUsed = row < GetGraphicsRowCount(m_tab);
                if (parts.name != nullptr)
                    SetProperty(parts.name->GetParentNode(), "display", isUsed ? "flex" : "none");
                const std::string name(GetGraphicsRowName(m_tab, row));
                if (isUsed && parts.name != nullptr && name != parts.shownName)
                {
                    parts.name->SetInnerRML(name);
                    parts.shownName = name;
                }
            }
            const OptionRowView view = DescribeRow(page, row);
            SetProperty(parts.text, "display", view.isBar ? "none" : "block");
            SetProperty(parts.bar, "display", view.isBar ? "flex" : "none");
            if (!view.isBar && parts.text != nullptr && view.text != parts.shownText)
            {
                parts.text->SetInnerRML(view.text);
                parts.shownText = view.text;
            }
            for (int step = 0; step < OptionStepCount; ++step)
                if (Rml::Element* diamond = parts.steps[static_cast<std::size_t>(step)])
                    diamond->SetClass("filled", step < view.filledSteps);
            if (parts.decrease != nullptr)
                parts.decrease->SetClass("off", !view.canDecrease);
            if (parts.increase != nullptr)
                parts.increase->SetClass("off", !view.canIncrease);

            // The kick of the arrows, and their flash while it lasts.
            parts.decreaseKick = std::max(parts.decreaseKick - deltaTime, 0.0f);
            parts.increaseKick = std::max(parts.increaseKick - deltaTime, 0.0f);
            SetProperty(parts.decrease, "transform", GetArrowTransform(parts.decreaseKick, true));
            SetProperty(parts.increase, "transform", GetArrowTransform(parts.increaseKick, false));
            if (parts.decrease != nullptr)
                parts.decrease->SetClass("kicked", parts.decreaseKick > 0.0f);
            if (parts.increase != nullptr)
                parts.increase->SetClass("kicked", parts.increaseKick > 0.0f);
        }

        // The letter beside the selected row, once the row has fully appeared: it comes and goes softly and slides from
        // row to row. Not for the tabs, SAVE, RESET TO DEFAULTS and BACK, which say what they do.
        const bool isRowSelected = m_selected.has_value() && MenuItems[*m_selected].page == page;
        const int selectedRow = isRowSelected ? MenuItems[*m_selected].row : -1;
        const bool isHintShown = selectedRow >= 0 && m_motion.GetReveal(FindPlaceOnPage(*m_selected)) >= 1.0f;
        if (isHintShown)
        {
            const bool isGraphics = page == MenuPage::Graphics;
            const float firstRowTop = isGraphics ? GraphicsFirstRowTop : DisplayFirstRowTop;
            float targetTop = firstRowTop + RowSpacing * static_cast<float>(selectedRow) - HintAboveRow;
            if (isGraphics)
                targetTop = std::max(targetTop, GraphicsHintTop);
            // Coming out of nothing, it appears in its place; otherwise it slides there, slowing down at the end (the
            // share of the way left it goes this frame: 1 - e^(-speed * time), the same at any frame rate).
            if (m_hintOpacity <= 0.0f)
                m_hintTop = targetTop;
            else
                m_hintTop += (targetTop - m_hintTop) * (1.0f - std::exp(-HintSlideSpeed * deltaTime));
            const OptionHint hint = isGraphics                ? GetGraphicsRowHint(m_tab, selectedRow)
                                    : page == MenuPage::Audio ? GetAudioRowHint(selectedRow)
                                                              : GetDisplayRowHint(selectedRow);
            if (shown->hintTitle != nullptr && shown->hintText != nullptr &&
                (shown->hintTitle->GetInnerRML() != hint.title || shown->hintText->GetInnerRML() != hint.text))
            {
                shown->hintTitle->SetInnerRML(Rml::String(hint.title));
                shown->hintText->SetInnerRML(Rml::String(hint.text));
            }
        }
        m_hintOpacity = MoveTowards(m_hintOpacity, isHintShown ? 1.0f : 0.0f, deltaTime / HintFadeDuration);
        SetOpacity(shown->hint, m_hintOpacity);
        SetProperty(shown->hint, "top", std::format("{:.1f}dp", m_hintTop));
    }

    void MainMenu::MoveSelection(int step)
    {
        // YES and NO of the warning stand side by side: only left and right go between them (see ChangeSelected).
        if (m_motion.GetPage() != MenuPage::SaveWarning)
            MoveAmongItems(step);
    }

    void MainMenu::MoveAmongItems(int step)
    {
        if (!m_isShown || !m_motion.CanPress())
            return;

        // The available items of the page, from the top.
        std::vector<int> items;
        for (int index = 0; index < ItemCount; ++index)
            if (MenuItems[index].page == m_motion.GetPage() && IsItemAvailable(index))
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
        // Enter on a row of options moves its value on, round from the last to the first; on the strip of the tabs it
        // chooses the next tab.
        const MenuItem& item = MenuItems[*m_selected];
        if (item.row >= 0 || item.action == ItemAction::Tabs)
        {
            if (!m_motion.CanPress())
                return;
            if (item.row >= 0)
                ChangeRow(item.page, item.row, 1, true);
            else
                ChooseTab(static_cast<int>(m_tab) + 1);
            return;
        }
        if (!IsItemAvailable(*m_selected))
            return;
        const int place = FindPlaceOnPage(*m_selected);
        if (m_motion.GetReveal(place) >= 1.0f)
            m_motion.Press(place);
    }

    void MainMenu::GoBack()
    {
        const MenuPage page = m_motion.GetPage();
        if (!m_isShown || page == MenuPage::Main || !m_motion.CanPress())
            return;

        LeavePage(page);
    }

    void MainMenu::ChangeSelected(int step)
    {
        // YES and NO of the warning stand side by side: the arrows left and right go between them, also from nothing
        // selected.
        if (m_motion.GetPage() == MenuPage::SaveWarning)
        {
            MoveAmongItems(step);
            return;
        }
        if (!m_isShown || !m_selected.has_value() || !m_motion.CanPress())
            return;
        const MenuItem& item = MenuItems[*m_selected];
        if (item.page != m_motion.GetPage())
            return;
        if (item.row >= 0)
            ChangeRow(item.page, item.row, step, false);
        else if (item.action == ItemAction::Tabs)
            ChooseTab(static_cast<int>(m_tab) + step);
    }

    void MainMenu::SetOptions(const GameOptions& options)
    {
        m_options = options;
        m_savedOptions = options;
    }

    void MainMenu::SetDefaultGraphicsOptions(const GraphicsOptions& options)
    {
        m_defaultGraphics = options;
    }

    void MainMenu::SetDisplayResolutions(const Platform::DisplayResolutions& resolutions)
    {
        m_resolutions = resolutions;
    }

    std::optional<GameOptions> MainMenu::TakeChangedOptions()
    {
        if (!std::exchange(m_areOptionsChanged, false))
            return std::nullopt;
        return m_options;
    }

    bool MainMenu::TakeOptionsToSave()
    {
        return std::exchange(m_areOptionsToSave, false);
    }

    float MainMenu::GetTitleOpacity() const noexcept
    {
        return m_titleOpacity;
    }

    bool MainMenu::IsItemAvailable(int itemIndex) const
    {
        const MenuItem& item = MenuItems[itemIndex];
        const bool isRowUsed = item.page != MenuPage::Graphics || item.row < GetGraphicsRowCount(m_tab);
        return IsAvailable(item) && isRowUsed && (item.action != ItemAction::Save || HasUnsavedOptions());
    }

    bool MainMenu::HasUnsavedOptions() const
    {
        return !AreSameOnScreen(m_options.display, m_savedOptions.display, m_resolutions) ||
               m_options.graphics != m_savedOptions.graphics || m_options.audio != m_savedOptions.audio;
    }

    void MainMenu::LeavePage(MenuPage page)
    {
        switch (page)
        {
            case MenuPage::Display:
            case MenuPage::Graphics:
            case MenuPage::Audio:
                if (HasUnsavedOptions())
                {
                    m_warnedPage = page;
                    m_motion.GoTo(MenuPage::SaveWarning);
                }
                else
                    m_motion.GoTo(MenuPage::Options);
                break;
            // Esc on the warning: back to the options, nothing decided.
            case MenuPage::SaveWarning:
                m_motion.GoTo(m_warnedPage);
                break;
            default:
                m_motion.GoTo(MenuPage::Main);
                break;
        }
    }

    MainMenu::OptionsPageElements* MainMenu::FindOptionsPage(MenuPage page)
    {
        if (page == MenuPage::Display)
            return &m_optionsPages[0];
        if (page == MenuPage::Graphics)
            return &m_optionsPages[1];
        if (page == MenuPage::Audio)
            return &m_optionsPages[2];
        return nullptr;
    }

    OptionRowView MainMenu::DescribeRow(MenuPage page, int row) const
    {
        if (page == MenuPage::Display)
            return DescribeDisplayRow(row, m_options.display, m_resolutions);
        if (page == MenuPage::Graphics)
            return DescribeGraphicsRow(m_tab, row, m_options.graphics);
        if (page == MenuPage::Audio)
            return DescribeAudioRow(row, m_options.audio);
        return {};
    }

    void MainMenu::ChangeRow(MenuPage page, int row, int step, bool wraps)
    {
        bool isChanged = false;
        if (page == MenuPage::Display)
            isChanged = ChangeDisplayRow(row, step, wraps, m_options.display, m_resolutions);
        else if (page == MenuPage::Graphics)
            isChanged = ChangeGraphicsRow(m_tab, row, step, wraps, m_options.graphics);
        else if (page == MenuPage::Audio)
            isChanged = ChangeAudioRow(row, step, m_options.audio);
        if (!isChanged)
            return;
        m_areOptionsChanged = true;
        RowElements& parts = FindOptionsPage(page)->rows[static_cast<std::size_t>(row)];
        (step < 0 ? parts.decreaseKick : parts.increaseKick) = ArrowKickDuration;
    }

    void MainMenu::SetRowSteps(MenuPage page, int row, int steps)
    {
        if (page == MenuPage::Display && SetDisplayRowSteps(row, steps, m_options.display))
            m_areOptionsChanged = true;
        else if (page == MenuPage::Audio && SetAudioRowSteps(row, steps, m_options.audio))
            m_areOptionsChanged = true;
    }

    void MainMenu::ResetOptions(MenuPage page)
    {
        if (page == MenuPage::Display)
        {
            // The options as the game comes, the resolution its window mode starts with; seen at once, saved by SAVE.
            const DisplayOptions old = std::exchange(m_options.display, DisplayOptions{});
            m_options.display.resolution = GetDefaultResolution(m_options.display.windowMode, m_resolutions);
            if (!AreSameOnScreen(m_options.display, old, m_resolutions))
                m_areOptionsChanged = true;
        }
        else if (page == MenuPage::Graphics && std::exchange(m_options.graphics, m_defaultGraphics) != m_defaultGraphics)
            m_areOptionsChanged = true;
        else if (page == MenuPage::Audio && std::exchange(m_options.audio, AudioOptions{}) != AudioOptions{})
            m_areOptionsChanged = true;
    }

    void MainMenu::ChooseTab(int tab)
    {
        m_tab = static_cast<GraphicsTab>((tab % GraphicsTabCount + GraphicsTabCount) % GraphicsTabCount);
    }

    void MainMenu::SaveOptions()
    {
        m_savedOptions = m_options;
        m_areOptionsToSave = true;
    }

    void MainMenu::DiscardOptions()
    {
        m_options = m_savedOptions;
        m_areOptionsChanged = true;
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
            // No fog on the warning: its frame is behind its answers (they are outlined instead, see MainMenu.rcss). None
            // behind the strip of the tabs either: the tab chosen is marked on its rail.
            if (element == nullptr || m_hovers[slot] <= 0.0f || MenuItems[index].page != m_motion.GetPage() ||
                MenuItems[index].page == MenuPage::SaveWarning || MenuItems[index].action == ItemAction::Tabs)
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
            if (id != item.id || item.page != m_motion.GetPage() || m_motion.GetReveal(place) < 1.0f || !m_motion.CanPress())
                continue;
            Select(index, true);

            // The strip of the tabs: the tab clicked (the tab or a part of it, its text or its marks).
            if (item.action == ItemAction::Tabs)
            {
                for (Rml::Element* target = event.GetTargetElement(); target != nullptr; target = target->GetParentNode())
                    if (const auto tab = std::ranges::find(m_tabs, target); tab != m_tabs.end())
                    {
                        ChooseTab(static_cast<int>(tab - m_tabs.begin()));
                        break;
                    }
                continue;
            }
            if (item.row < 0)
            {
                m_motion.Press(place);
                continue;
            }

            // A row of options: what in it was clicked. An arrow moves the value a step; a diamond of a bar sets it to
            // so many steps; anything else (the name, the word) moves it on like Enter.
            const RowElements& parts = FindOptionsPage(item.page)->rows[static_cast<std::size_t>(item.row)];
            const Rml::Element* target = event.GetTargetElement();
            const auto diamond = std::ranges::find(parts.steps, target);
            if (target == parts.decrease || target == parts.increase)
                ChangeRow(item.page, item.row, target == parts.decrease ? -1 : 1, false);
            else if (diamond != parts.steps.end())
                SetRowSteps(item.page, item.row, static_cast<int>(diamond - parts.steps.begin()) + 1);
            else
                ChangeRow(item.page, item.row, 1, true);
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
            case ItemAction::OpenOptions:
                m_motion.GoTo(MenuPage::Options);
                break;
            case ItemAction::OpenDisplay:
                m_motion.GoTo(MenuPage::Display);
                break;
            case ItemAction::OpenGraphics:
                ChooseTab(0);
                m_motion.GoTo(MenuPage::Graphics);
                break;
            case ItemAction::OpenAudio:
                m_motion.GoTo(MenuPage::Audio);
                break;
            case ItemAction::Back:
                LeavePage(MenuItems[itemIndex].page);
                break;
            case ItemAction::Save:
                SaveOptions();
                break;
            case ItemAction::Reset:
                ResetOptions(MenuItems[itemIndex].page);
                break;
            case ItemAction::SaveAndLeave:
                SaveOptions();
                m_motion.GoTo(MenuPage::Options);
                break;
            case ItemAction::DiscardAndLeave:
                DiscardOptions();
                m_motion.GoTo(MenuPage::Options);
                break;
            case ItemAction::Setting:
            case ItemAction::Tabs:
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
