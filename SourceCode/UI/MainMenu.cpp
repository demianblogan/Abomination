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
            // To the page above (see MainMenu::GetParentPage).
            Back,
            NewGame,
            Quit,
            // A row of options: changed at once, without a pulse (see MainMenu::ChangeRow).
            Setting,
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
            {"options-graphics", MenuPage::Options, ItemAction::None},
            {"options-audio", MenuPage::Options, ItemAction::None},
            {"options-controls", MenuPage::Options, ItemAction::None},
            {"options-gameplay", MenuPage::Options, ItemAction::None},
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
        };
        static_assert(std::size(MenuItems) == 28);
        static_assert(DisplayRowCount == 6);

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

        // The rows of options: where the first one is and how far apart they are (dp, see MainMenu.rcss), and where the
        // letter of the hint stands beside the selected one (its top, that far above the row).
        constexpr float FirstRowTop = 240.0f;
        constexpr float RowSpacing = 60.0f;
        constexpr float HintAboveRow = 100.0f;

        // How fast the letter slides to another row (the share of the way left it goes in a second, roughly), and how
        // long it takes to come and go; how long the title of the menu takes to give way to the title of a page.
        constexpr float HintSlideSpeed = 14.0f;
        constexpr float HintFadeDuration = 0.15f;
        constexpr float TitleFadeDuration = 0.25f;

        // The pages of options, with a title of their own instead of the title of the menu.
        bool IsOptionsPage(MenuPage page)
        {
            return page == MenuPage::Display || page == MenuPage::SaveWarning;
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
                         document.GetElementById("display-page"), document.GetElementById("warning-page")};
        menu->m_creditsLetter = document.GetElementById("credits-letter");
        menu->m_hint = document.GetElementById("display-hint");
        menu->m_hintTitle = document.GetElementById("display-hint-title");
        menu->m_hintText = document.GetElementById("display-hint-text");
        menu->m_displayTitle = document.GetElementById("display-title");
        menu->m_optionsShade = document.GetElementById("options-shade");
        menu->m_warningShade = document.GetElementById("warning-shade");

        // The parts of every row, found by their classes inside it (see MainMenu.rml).
        for (int row = 0; row < DisplayRowCount; ++row)
        {
            Rml::Element* element = document.GetElementById(std::format("display-row-{}", row));
            if (element == nullptr)
                continue;
            RowElements& parts = menu->m_rows[static_cast<std::size_t>(row)];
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
            const bool isKept = m_isDisplayKept && index == static_cast<std::size_t>(MenuPage::Display);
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
                // The display options under the warning: seen, still.
                if (element != nullptr && m_isDisplayKept && item.page == MenuPage::Display)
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
            const bool isDisabledRow =
                item.row >= 0 && DescribeDisplayRow(item.row, m_options.display, m_resolutions).isDisabled;
            const glm::vec4 color =
                IsItemAvailable(index) && !isDisabledRow ? glm::mix(RestColor, LitColor, hover) : GreyColor;
            // Back from the warning the display options are seen at once, not appearing anew.
            SetOpacity(element, m_isDisplayKept ? 1.0f : reveal);
            // A row of options grows by its name alone: its carousel stays where it is.
            Rml::Element* growing = item.row >= 0 ? m_rows[static_cast<std::size_t>(item.row)].name : element;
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

        // The display options are kept under the warning until they have fully appeared again after it, or another page
        // comes.
        // Leaving for the sections of the options, they fade out with the warning.
        if (page == MenuPage::SaveWarning)
            m_isDisplayKept = true;
        else if (page != MenuPage::Display || m_motion.GetReveal(DisplayRowCount + 2) >= 1.0f)
            m_isDisplayKept = false;
        const bool isLeavingWarning = page == MenuPage::SaveWarning && m_motion.GetNextPage() == MenuPage::Options;
        SetOpacity(m_pages[static_cast<std::size_t>(MenuPage::Display)], isLeavingWarning ? warningReveal : 1.0f);
        if (page == MenuPage::Display)
            SetOpacity(m_displayTitle, m_isDisplayKept ? 1.0f : m_motion.GetReveal(0));

        if (page != MenuPage::Display)
        {
            m_hintOpacity = 0.0f;
            SetOpacity(m_hint, 0.0f);
            return;
        }

        // Every row shows its value: a word, or the bar of diamonds; an arrow is dim where the value can go no further.
        for (int row = 0; row < DisplayRowCount; ++row)
        {
            RowElements& parts = m_rows[static_cast<std::size_t>(row)];
            const OptionRowView view = DescribeDisplayRow(row, m_options.display, m_resolutions);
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
        }

        // The letter beside the selected row, once the row has fully appeared: it comes and goes softly and slides from
        // row to row. Not for RESET TO DEFAULTS and BACK, which say what they do.
        const int selectedRow = m_selected.has_value() ? MenuItems[*m_selected].row : -1;
        const bool isHintShown = selectedRow >= 0 && m_motion.GetReveal(FindPlaceOnPage(*m_selected)) >= 1.0f;
        if (isHintShown)
        {
            const float targetTop = FirstRowTop + RowSpacing * static_cast<float>(selectedRow) - HintAboveRow;
            // Coming out of nothing, it appears in its place; otherwise it slides there, slowing down at the end (the
            // share of the way left it goes this frame: 1 - e^(-speed * time), the same at any frame rate).
            if (m_hintOpacity <= 0.0f)
                m_hintTop = targetTop;
            else
                m_hintTop += (targetTop - m_hintTop) * (1.0f - std::exp(-HintSlideSpeed * deltaTime));
            const OptionHint hint = GetDisplayRowHint(selectedRow);
            if (m_hintTitle != nullptr && m_hintTitle->GetInnerRML() != hint.title)
            {
                m_hintTitle->SetInnerRML(Rml::String(hint.title));
                m_hintText->SetInnerRML(Rml::String(hint.text));
            }
        }
        m_hintOpacity = MoveTowards(m_hintOpacity, isHintShown ? 1.0f : 0.0f, deltaTime / HintFadeDuration);
        SetOpacity(m_hint, m_hintOpacity);
        SetProperty(m_hint, "top", std::format("{:.1f}dp", m_hintTop));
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
        // Enter on a row of options moves its value on, round from the last to the first.
        if (const int row = MenuItems[*m_selected].row; row >= 0)
        {
            if (m_motion.CanPress())
                ChangeRow([this, row](DisplayOptions& options)
                          { return ChangeDisplayRow(row, 1, true, options, m_resolutions); });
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
            ChangeRow([this, &item, step](DisplayOptions& options)
                      { return ChangeDisplayRow(item.row, step, false, options, m_resolutions); });
    }

    void MainMenu::SetOptions(const GameOptions& options)
    {
        m_options = options;
        m_savedOptions = options;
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
        return IsAvailable(item) && (item.action != ItemAction::Save || HasUnsavedOptions());
    }

    bool MainMenu::HasUnsavedOptions() const
    {
        return !AreSameOnScreen(m_options.display, m_savedOptions.display, m_resolutions);
    }

    void MainMenu::LeavePage(MenuPage page)
    {
        switch (page)
        {
            case MenuPage::Display:
                m_motion.GoTo(HasUnsavedOptions() ? MenuPage::SaveWarning : MenuPage::Options);
                break;
            // Esc on the warning: back to the options, nothing decided.
            case MenuPage::SaveWarning:
                m_motion.GoTo(MenuPage::Display);
                break;
            default:
                m_motion.GoTo(MenuPage::Main);
                break;
        }
    }

    void MainMenu::ChangeRow(const std::function<bool(DisplayOptions&)>& change)
    {
        if (change(m_options.display))
            m_areOptionsChanged = true;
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
            // No fog on the warning: its frame is behind its answers (they are outlined instead, see MainMenu.rcss).
            if (element == nullptr || m_hovers[slot] <= 0.0f || MenuItems[index].page != m_motion.GetPage() ||
                MenuItems[index].page == MenuPage::SaveWarning)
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
            if (item.row < 0)
            {
                m_motion.Press(place);
                continue;
            }

            // A row of options: what in it was clicked. An arrow moves the value a step; a diamond of a bar sets it to
            // so many steps; anything else (the name, the word) moves it on like Enter.
            const RowElements& parts = m_rows[static_cast<std::size_t>(item.row)];
            const Rml::Element* target = event.GetTargetElement();
            const int row = item.row;
            const auto diamond = std::ranges::find(parts.steps, target);
            if (target == parts.decrease || target == parts.increase)
            {
                const int step = target == parts.decrease ? -1 : 1;
                ChangeRow([this, row, step](DisplayOptions& options)
                          { return ChangeDisplayRow(row, step, false, options, m_resolutions); });
            }
            else if (diamond != parts.steps.end())
            {
                const int steps = static_cast<int>(diamond - parts.steps.begin()) + 1;
                ChangeRow([row, steps](DisplayOptions& options) { return SetDisplayRowSteps(row, steps, options); });
            }
            else
            {
                ChangeRow([this, row](DisplayOptions& options)
                          { return ChangeDisplayRow(row, 1, true, options, m_resolutions); });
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
            case ItemAction::OpenOptions:
                m_motion.GoTo(MenuPage::Options);
                break;
            case ItemAction::OpenDisplay:
                m_motion.GoTo(MenuPage::Display);
                break;
            case ItemAction::Back:
                LeavePage(MenuItems[itemIndex].page);
                break;
            case ItemAction::Save:
                SaveOptions();
                break;
            case ItemAction::Reset:
                // The options as the game comes, the resolution its window mode starts with; seen at once, saved by SAVE.
                ChangeRow(
                    [this](DisplayOptions& options)
                    {
                        const DisplayOptions old = std::exchange(options, DisplayOptions{});
                        options.resolution = GetDefaultResolution(options.windowMode, m_resolutions);
                        return !AreSameOnScreen(options, old, m_resolutions);
                    });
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
