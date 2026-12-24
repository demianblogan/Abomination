#include "UI/OptionsMenu.h"

#include "Platform/KeyLabels.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>
#include <glm/common.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <span>
#include <string_view>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // Whether element is part of container: container itself or something inside it (false for no container).
        bool IsInside(const Rml::Element* element, const Rml::Element* container)
        {
            for (; element != nullptr && container != nullptr; element = element->GetParentNode())
                if (element == container)
                    return true;
            return false;
        }

        // What an item does when its press is over.
        enum class ItemAction
        {
            // Not available yet: grey, ignores the mouse.
            None,
            OpenDisplay,
            OpenGraphics,
            OpenAudio,
            OpenControls,
            OpenGameplay,
            OpenLanguage,
            // To the page above, or the options closing (see OptionsMenu::LeavePage).
            Back,
            // A row of options: changed at once, without a pulse (see OptionsMenu::ChangeRow).
            Setting,
            // The strip of the tabs of a page: a tab chosen at once, without a pulse.
            Tabs,
            // A line of KEY BINDINGS: Enter or a click waits for a key (see OptionsMenu::BindInput).
            Binding,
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
            // A line of KEY BINDINGS: its place in the window of the list, from 0 at the top; -1 for every other item.
            int slot = -1;
        };

        constexpr MenuItem MenuItems[] = {
            // The list of the sections.
            {"options-display", MenuPage::Options, ItemAction::OpenDisplay},
            {"options-graphics", MenuPage::Options, ItemAction::OpenGraphics},
            {"options-audio", MenuPage::Options, ItemAction::OpenAudio},
            {"options-controls", MenuPage::Options, ItemAction::OpenControls},
            {"options-gameplay", MenuPage::Options, ItemAction::OpenGameplay},
            {"options-language", MenuPage::Options, ItemAction::OpenLanguage},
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
            {"warning-yes", MenuPage::Question, ItemAction::SaveAndLeave},
            {"warning-no", MenuPage::Question, ItemAction::DiscardAndLeave},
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
            {"controls-tabs", MenuPage::Controls, ItemAction::Tabs},
            {"controls-row-0", MenuPage::Controls, ItemAction::Setting, 0},
            {"controls-row-1", MenuPage::Controls, ItemAction::Setting, 1},
            {"controls-row-2", MenuPage::Controls, ItemAction::Setting, 2},
            {"controls-row-3", MenuPage::Controls, ItemAction::Setting, 3},
            {"controls-row-4", MenuPage::Controls, ItemAction::Setting, 4},
            {"controls-row-5", MenuPage::Controls, ItemAction::Setting, 5},
            {"controls-line-0", MenuPage::Controls, ItemAction::Binding, -1, 0},
            {"controls-line-1", MenuPage::Controls, ItemAction::Binding, -1, 1},
            {"controls-line-2", MenuPage::Controls, ItemAction::Binding, -1, 2},
            {"controls-line-3", MenuPage::Controls, ItemAction::Binding, -1, 3},
            {"controls-line-4", MenuPage::Controls, ItemAction::Binding, -1, 4},
            {"controls-line-5", MenuPage::Controls, ItemAction::Binding, -1, 5},
            {"controls-line-6", MenuPage::Controls, ItemAction::Binding, -1, 6},
            {"controls-save", MenuPage::Controls, ItemAction::Save},
            {"controls-reset", MenuPage::Controls, ItemAction::Reset},
            {"controls-back", MenuPage::Controls, ItemAction::Back},
            {"gameplay-tabs", MenuPage::Gameplay, ItemAction::Tabs},
            {"gameplay-row-0", MenuPage::Gameplay, ItemAction::Setting, 0},
            {"gameplay-row-1", MenuPage::Gameplay, ItemAction::Setting, 1},
            {"gameplay-row-2", MenuPage::Gameplay, ItemAction::Setting, 2},
            {"gameplay-row-3", MenuPage::Gameplay, ItemAction::Setting, 3},
            {"gameplay-row-4", MenuPage::Gameplay, ItemAction::Setting, 4},
            {"gameplay-save", MenuPage::Gameplay, ItemAction::Save},
            {"gameplay-reset", MenuPage::Gameplay, ItemAction::Reset},
            {"gameplay-back", MenuPage::Gameplay, ItemAction::Back},
            {"language-row-0", MenuPage::Language, ItemAction::Setting, 0},
            {"language-save", MenuPage::Language, ItemAction::Save},
            {"language-reset", MenuPage::Language, ItemAction::Reset},
            {"language-back", MenuPage::Language, ItemAction::Back},
        };
        static_assert(std::size(MenuItems) == 68);

        // The items as every menu has them (see MenuScreen), in the same order.
        constexpr auto MenuItemInfos = [] {
            std::array<MenuItemInfo, std::size(MenuItems)> infos{};
            for (std::size_t index = 0; index < infos.size(); ++index)
                infos[index] = {MenuItems[index].id, MenuItems[index].page, MenuItems[index].action != ItemAction::None};
            return infos;
        }();

        // The pages and the ids of their elements in the document.
        constexpr std::pair<MenuPage, std::string_view> Pages[] = {
            {MenuPage::Options, "options-page"},   {MenuPage::Display, "display-page"},
            {MenuPage::Question, "warning-page"}, {MenuPage::Graphics, "graphics-page"},
            {MenuPage::Audio, "audio-page"},         {MenuPage::Controls, "controls-page"},
            {MenuPage::Gameplay, "gameplay-page"},   {MenuPage::Language, "language-page"},
        };
        static_assert(DisplayRowCount == 6 && MaxGraphicsRowCount == 5 && AudioRowCount == 7 && MouseRowCount == 4 &&
                      GamepadRowCount == 6 && MaxGameplayRowCount == 5);

        // The pages of options, each with a page of its own in the document.
        constexpr MenuPage OptionsPages[] = {MenuPage::Display, MenuPage::Graphics, MenuPage::Audio, MenuPage::Controls,
                                             MenuPage::Gameplay, MenuPage::Language};

        // KEY BINDINGS: the entries of the list, the lines of the actions with the rule above the fixed ones (it comes
        // after the actions the player binds), and how many of them the window shows.
        constexpr int RuleEntry = RebindableActionCount;
        constexpr int BindingEntryCount = BindingLineCount + 1;
        constexpr int VisibleLineCount = 7;
        constexpr int MaxBindingScroll = BindingEntryCount - VisibleLineCount;

        // The line of an entry of the list; -1 for the rule (and past the ends).
        int GetEntryLine(int entry)
        {
            if (entry < 0 || entry >= BindingEntryCount || entry == RuleEntry)
                return -1;
            return entry < RuleEntry ? entry : entry - 1;
        }

        // What a key cap shows for an input: its name, and the picture of the mouse before a button of the mouse.
        struct InputLabel
        {
            std::string text;
            std::string_view mouse;
        };

        InputLabel DescribeInput(const BoundInput& input)
        {
            if (const Input::Key* key = std::get_if<Input::Key>(&input))
                return {Platform::GetKeyLabel(*key), {}};
            if (const Input::MouseButton* button = std::get_if<Input::MouseButton>(&input))
                switch (*button)
                {
                    case Input::MouseButton::Left:
                        return {"LEFT", "Images/MouseLeft.png"};
                    case Input::MouseButton::Right:
                        return {"RIGHT", "Images/MouseRight.png"};
                    case Input::MouseButton::Middle:
                        return {"MIDDLE", "Images/MouseMiddle.png"};
                    case Input::MouseButton::Back:
                        return {"MOUSE 4", "Images/MouseSide.png"};
                    case Input::MouseButton::Forward:
                        return {"MOUSE 5", "Images/MouseSide.png"};
                }
            // An empty key: a dash.
            return {"\u2014", {}};
        }

        // The name of an input in the words under the list: "F", "LEFT BUTTON".
        std::string NameInput(const BoundInput& input)
        {
            const InputLabel label = DescribeInput(input);
            const bool isMainButton = std::holds_alternative<Input::MouseButton>(input) && !label.text.starts_with("MOUSE");
            return isMainButton ? label.text + " BUTTON" : label.text;
        }

        // A tab: its name dim at rest, light under the mouse, lightest when chosen. Under the mouse a thin dim line grows
        // out from the middle under the name; chosen, it grows on to the whole width, thicker, and turns golden, and
        // the diamonds at its ends appear (dp, see Options.rcss: a tab is 290 dp wide, the rail 53 dp under its top).
        constexpr glm::vec4 TabRestColor{0.549f, 0.510f, 0.439f, 1.0f};
        constexpr glm::vec4 TabHoverColor{0.902f, 0.839f, 0.690f, 1.0f};
        constexpr glm::vec4 TabChosenColor{0.941f, 0.902f, 0.800f, 1.0f};
        constexpr glm::vec4 TabLineColor{0.549f, 0.478f, 0.345f, 1.0f};
        constexpr glm::vec4 TabGoldColor{0.788f, 0.643f, 0.369f, 1.0f};
        constexpr float TabWidth = 290.0f;
        constexpr float TabHoverLineWidth = 170.0f;
        constexpr float TabChosenLineWidth = 230.0f;
        constexpr float TabHoverDuration = 0.2f;
        constexpr float TabChooseDuration = 0.25f;

        // Starts and ends softly: 0 and 1 stay, the middle is passed faster (smoothstep).
        float Ease(float value)
        {
            return value * value * (3.0f - 2.0f * value);
        }

        // The rows of options: where the first one is on the Display and on the Graphics page (under its tabs) and how
        // far apart they are (dp, see Options.rcss), and where the letter of the hint stands beside the selected one (its
        // top, that far above the row; on the Graphics page never higher than under the strip of the tabs).
        constexpr float DisplayFirstRowTop = 240.0f;
        constexpr float TabbedFirstRowTop = 260.0f;
        constexpr float RowSpacing = 60.0f;
        constexpr float HintAboveRow = 100.0f;
        constexpr float TabbedHintTop = 230.0f;
        // The large letter with a picture does not move: from under the strip of the tabs down past the rows.
        constexpr float LargeHintTop = 228.0f;

        // KEY BINDINGS: where the first line of the window is (dp, see Options.rcss), and the lowest the letter goes; the
        // window is 420 dp high, the rail of its scroll as high.
        constexpr float BindingFirstLineTop = 264.0f;
        constexpr float BindingHintBottom = 600.0f;
        constexpr float ScrollRailHeight = 420.0f;

        // A key refused shakes for so long, so far at most (dp); the words under the list stay so long, and fade so long.
        constexpr float TakenShakeDuration = 0.32f;
        constexpr float TakenShakeDistance = 7.0f;
        constexpr float NoticeDuration = 2.2f;
        constexpr float NoticeFadeDuration = 0.3f;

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
        // back smoothly. The left arrow is the right one turned around (see Options.rcss), so it keeps its turn.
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
                   page == MenuPage::Controls || page == MenuPage::Gameplay || page == MenuPage::Language ||
                   page == MenuPage::Question;
        }

    }

    std::unique_ptr<OptionsMenu> OptionsMenu::Load(Rml::Context& context, const std::string& documentPath)
    {
        // The constructor is private, so not std::make_unique.
        std::unique_ptr<OptionsMenu> menu(new OptionsMenu());
        if (!menu->LoadDocument(context, documentPath, MenuItemInfos, Pages))
            return menu;

        Rml::ElementDocument& document = *menu->m_document;
        menu->m_optionsShade = document.GetElementById("options-shade");
        for (int tab = 0; tab < GraphicsTabCount; ++tab)
            menu->m_tabs[static_cast<std::size_t>(tab)] = document.GetElementById(std::format("graphics-tab-{}", tab));
        for (std::size_t tab = 0; tab < menu->m_controlsTabs.size(); ++tab)
            menu->m_controlsTabs[tab] = document.GetElementById(std::format("controls-tab-{}", tab));
        for (std::size_t tab = 0; tab < menu->m_gameplayTabs.size(); ++tab)
            menu->m_gameplayTabs[tab] = document.GetElementById(std::format("gameplay-tab-{}", tab));

        // The Controls page: its two halves, the lines of the list and their keys (by their classes, see Options.rml).
        menu->m_controlsRows = document.GetElementById("controls-rows");
        menu->m_gamepadLetter.Find(document);
        menu->m_keyList = document.GetElementById("controls-keys");
        menu->m_scrollThumb = document.GetElementById("controls-thumb");
        menu->m_moreUp = document.GetElementById("controls-more-up");
        menu->m_moreDown = document.GetElementById("controls-more-down");
        menu->m_notice = document.GetElementById("controls-notice");
        for (std::size_t slot = 0; slot < menu->m_bindingLines.size(); ++slot)
        {
            Rml::Element* line = document.GetElementById(std::format("controls-line-{}", slot));
            if (line == nullptr)
                continue;
            BindingLineElements& parts = menu->m_bindingLines[slot];
            parts.name = line->QuerySelector(".name");
            parts.rule = line->QuerySelector(".rule");
            Rml::ElementList caps;
            line->GetElementsByClassName(caps, "cap");
            for (std::size_t column = 0; column < parts.keys.size() && column < caps.size(); ++column)
            {
                KeyCapElements& key = parts.keys[column];
                key.cap = caps[column];
                key.cell = key.cap->GetParentNode();
                key.label = key.cap->QuerySelector(".label");
                key.mouse = key.cap->QuerySelector(".mouse");
            }
        }

        // The parts of the pages of options, by the ids that begin with the name of the page ("display-hint"); the parts
        // of every row found by their classes inside it (see Options.rml).
        for (const MenuPage page : OptionsPages)
        {
            const std::string_view name = page == MenuPage::Display    ? "display"
                                          : page == MenuPage::Graphics ? "graphics"
                                          : page == MenuPage::Audio    ? "audio"
                                          : page == MenuPage::Controls ? "controls"
                                          : page == MenuPage::Gameplay ? "gameplay"
                                                                       : "language";
            OptionsPageElements& elements = *menu->FindOptionsPage(page);
            elements.hint = document.GetElementById(std::format("{}-hint", name));
            elements.hintTitle = document.GetElementById(std::format("{}-hint-title", name));
            elements.hintText = document.GetElementById(std::format("{}-hint-text", name));
            elements.hintPicture = document.GetElementById(std::format("{}-hint-picture", name));
            elements.hintValues = document.GetElementById(std::format("{}-hint-values", name));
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
                parts.track = element->QuerySelector(".track");
                parts.fill = element->QuerySelector(".fill");
                parts.knob = element->QuerySelector(".knob");
                parts.number = element->QuerySelector(".number");
                parts.decrease = element->QuerySelector(".decrease");
                parts.increase = element->QuerySelector(".increase");
            }
        }

        // A slider held follows the mouse over the whole window, and is let go wherever the button is released.
        document.AddEventListener(Rml::EventId::Mousemove, menu.get());
        document.AddEventListener(Rml::EventId::Mouseup, menu.get());
        return menu;
    }

    void OptionsMenu::Open(float firstDelay)
    {
        Show(MenuPage::Options, firstDelay);
        m_titleOpacity = 1.0f;
        m_hintOpacity = 0.0f;
        m_isClosing = false;
        m_waitingLine.reset();
        m_draggedSlider.reset();
        Update(0.0f);
    }

    void OptionsMenu::Close()
    {
        Hide();
        m_titleOpacity = 1.0f;
        m_waitingLine.reset();
        m_draggedSlider.reset();
    }

    bool OptionsMenu::TakeClosing()
    {
        return std::exchange(m_isClosing, false);
    }

    void OptionsMenu::Update(float deltaTime)
    {
        UpdateItems(deltaTime);
        // BACK on the list of the sections: the options have faded out.
        if (IsShown() && m_motion.GetPage() == MenuPage::None)
            Close();
    }

    bool OptionsMenu::IsItemDimmed(int itemIndex) const
    {
        // A row that cannot be changed now (the FPS limit with V-Sync) is grey, but can be selected for its hint; so is a
        // line of the keys that cannot be changed.
        const MenuItem& item = MenuItems[itemIndex];
        return (item.row >= 0 && DescribeRow(item.page, item.row).isDisabled) ||
               (item.slot >= 0 && IsBindingLineFixed(GetSlotLine(item.slot)));
    }

    Rml::Element* OptionsMenu::FindGrowingPart(int itemIndex, float hover, float reveal, float deltaTime)
    {
        // A row of options grows by its name alone: its carousel stays where it is; so does a line of the keys. The strip
        // of the tabs by the tab chosen alone.
        const MenuItem& item = MenuItems[itemIndex];
        if (item.row >= 0)
            return FindOptionsPage(item.page)->rows[static_cast<std::size_t>(item.row)].name;
        if (item.slot >= 0)
            return m_bindingLines[static_cast<std::size_t>(item.slot)].name;
        if (item.action == ItemAction::Tabs)
        {
            // The tabs grow each by itself: the mouse over the strip selects it, but only the tab under the mouse grows;
            // from the keyboard the tab chosen does.
            UpdateTabs(item.page, m_isSelectedByMouse ? 0.0f : hover, reveal, deltaTime);
            return nullptr;
        }
        return GetItemElement(itemIndex);
    }

    bool OptionsMenu::CanMouseSelect() const
    {
        return !m_waitingLine.has_value();
    }

    bool OptionsMenu::HasFog(int itemIndex) const
    {
        // None behind the strip of the tabs (the tab chosen is marked on its rail), as none on the question.
        return MenuScreen::HasFog(itemIndex) && MenuItems[itemIndex].action != ItemAction::Tabs;
    }

    void OptionsMenu::UpdatePage(float deltaTime)
    {
        const MenuPage page = m_motion.GetPage();

        // The title of the menu gives way to the title of a page of options (and the dark comes in its place), already
        // while the page before fades out; between two pages of options it stays away.
        const bool isOptionsPageNext = IsShown() && IsOptionsPage(m_motion.GetNextPage().value_or(page));
        m_titleOpacity = MoveTowards(m_titleOpacity, isOptionsPageNext ? 0.0f : 1.0f, deltaTime / TitleFadeDuration);
        SetOpacity(m_optionsShade, 1.0f - m_titleOpacity);

        // The hints of the pages not shown are away.
        OptionsPageElements* shown = FindOptionsPage(page);
        for (const MenuPage optionsPage : OptionsPages)
            if (optionsPage != page)
                SetOpacity(FindOptionsPage(optionsPage)->hint, 0.0f);

        // The letter of the GAMEPAD tab is there with the tab, whatever is selected.
        const bool isGamepadTab = page == MenuPage::Controls && m_controlsTab == ControlsTab::Gamepad;
        m_gamepadLetter.Update(isGamepadTab && m_motion.GetReveal(0) >= 1.0f,
                               m_selected.has_value() ? MenuItems[*m_selected].row : -1, m_options.controls.gamepad,
                               m_gamepad, deltaTime);
        if (shown == nullptr)
        {
            m_hintOpacity = 0.0f;
            return;
        }
        SetOpacity(shown->title, GetKeptPage().has_value() ? 1.0f : m_motion.GetReveal(0));

        // The tab chosen is lit, the others dim (see Options.rcss).
        const std::span<Rml::Element* const> tabs = GetTabElements(page);
        for (std::size_t tab = 0; tab < tabs.size(); ++tab)
            if (tabs[tab] != nullptr)
                tabs[tab]->SetClass("on", static_cast<int>(tab) == GetTab(page));

        // The Controls page shows rows (of the mouse or of the gamepad) or the list of the keys, by its tab.
        if (page == MenuPage::Controls)
        {
            SetProperty(m_controlsRows, "display", m_controlsTab != ControlsTab::KeyBindings ? "block" : "none");
            SetProperty(m_keyList, "display", m_controlsTab == ControlsTab::KeyBindings ? "block" : "none");
            UpdateBindings(deltaTime);
        }

        // Every row shows its value: a word, or a slider and its number; an arrow is dim where the value can go no further.
        // On the pages with tabs every row has the name of its row of the tab chosen, and the rows the tab does not use
        // are taken away.
        for (int row = 0; row < MaxRowCount; ++row)
        {
            RowElements& parts = shown->rows[static_cast<std::size_t>(row)];
            if (page == MenuPage::Graphics || page == MenuPage::Controls || page == MenuPage::Gameplay)
            {
                const bool isUsed = row < (page == MenuPage::Graphics   ? GetGraphicsRowCount(m_tab)
                                           : page == MenuPage::Controls ? GetControlsRowCount(m_controlsTab)
                                                                        : GetGameplayRowCount(m_gameplayTab));
                if (parts.name != nullptr)
                    SetProperty(parts.name->GetParentNode(), "display", isUsed ? "flex" : "none");
                const std::string name(page == MenuPage::Graphics   ? GetGraphicsRowName(m_tab, row)
                                       : page == MenuPage::Controls ? GetControlsRowHint(m_controlsTab, row).title
                                                                    : GetGameplayRowName(m_gameplayTab, row));
                if (isUsed && parts.name != nullptr && name != parts.shownName)
                {
                    parts.name->SetInnerRML(name);
                    parts.shownName = name;
                }
            }
            const OptionRowView view = DescribeRow(page, row);
            SetProperty(parts.text, "display", view.isBar ? "none" : "block");
            SetProperty(parts.bar, "display", view.isBar ? "flex" : "none");
            Rml::Element* shownText = view.isBar ? parts.number : parts.text;
            if (shownText != nullptr && view.text != parts.shownText)
            {
                shownText->SetInnerRML(view.text);
                parts.shownText = view.text;
            }
            // The fill of the slider up to its knob, both by the share of the steps along the track.
            if (view.isBar)
            {
                const std::string share = std::format("{}%", view.filledSteps * 100 / OptionStepCount);
                SetProperty(parts.fill, "width", share);
                SetProperty(parts.knob, "left", share);
            }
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
        // A line of the keys has one too, with what can be done with it. The GAMEPAD tab has a letter of its own.
        const bool isOnPage = m_selected.has_value() && MenuItems[*m_selected].page == page;
        const int selectedRow = isOnPage ? MenuItems[*m_selected].row : -1;
        const int selectedSlot = isOnPage ? MenuItems[*m_selected].slot : -1;
        const bool isHintShown =
            (selectedRow >= 0 || selectedSlot >= 0) && !isGamepadTab &&
            m_motion.GetReveal(FindPlaceOnPage(*m_selected)) >= 1.0f;
        // A letter with a picture is large and stays in its place, a small one stands beside its row: between the two the
        // letter goes away first, then comes as the other one.
        bool isHintChanging = false;
        if (isHintShown)
        {
            const bool isTabbed = page == MenuPage::Graphics || page == MenuPage::Controls || page == MenuPage::Gameplay;
            float targetTop = 0.0f;
            OptionHint hint;
            std::string words;
            if (selectedSlot >= 0)
            {
                const int line = GetSlotLine(selectedSlot);
                targetTop = std::clamp(BindingFirstLineTop + RowSpacing * static_cast<float>(selectedSlot) - HintAboveRow,
                                       TabbedHintTop, BindingHintBottom);
                hint = GetBindingLineHint(line);
                const std::string_view help = IsBindingLineFixed(line)  ? "This key cannot be changed."
                                              : m_waitingLine.has_value() ? "Press a key or a button of the mouse. Esc: "
                                                                            "leave it as it was."
                                                                          : "Enter: a new key. Delete: none.";
                words = std::format("{}<br/><br/>{}", hint.text, help);
            }
            else
            {
                const float firstRowTop = isTabbed ? TabbedFirstRowTop : DisplayFirstRowTop;
                targetTop = firstRowTop + RowSpacing * static_cast<float>(selectedRow) - HintAboveRow;
                if (isTabbed)
                    targetTop = std::max(targetTop, TabbedHintTop);
                hint = page == MenuPage::Graphics   ? GetGraphicsRowHint(m_tab, selectedRow)
                       : page == MenuPage::Audio    ? GetAudioRowHint(selectedRow)
                       : page == MenuPage::Controls ? GetControlsRowHint(m_controlsTab, selectedRow)
                       : page == MenuPage::Gameplay ? GetGameplayRowHint(m_gameplayTab, selectedRow)
                       : page == MenuPage::Language ? GetLanguageRowHint(selectedRow)
                                                    : GetDisplayRowHint(selectedRow);
                words = hint.text;
            }
            const std::optional<OptionPicture> picture =
                shown->hintPicture != nullptr ? FindOptionPicture(hint.title, m_options) : std::nullopt;
            if (picture.has_value())
                targetTop = LargeHintTop;
            isHintChanging = picture.has_value() == shown->shownPicture.empty() && m_hintOpacity > 0.0f;
            if (!isHintChanging)
                ShowHintPicture(*shown, hint.title, picture);

            // Coming out of nothing, it appears in its place; otherwise it slides there, slowing down at the end (the
            // share of the way left it goes this frame: 1 - e^(-speed * time), the same at any frame rate).
            if (m_hintOpacity <= 0.0f)
                m_hintTop = targetTop;
            else if (!isHintChanging)
                m_hintTop += (targetTop - m_hintTop) * (1.0f - std::exp(-HintSlideSpeed * deltaTime));
            const std::string shownHint = std::format("{}|{}", hint.title, words);
            if (shown->hintTitle != nullptr && shown->hintText != nullptr && shownHint != shown->shownHint &&
                !isHintChanging)
            {
                shown->hintTitle->SetInnerRML(Rml::String(hint.title));
                shown->hintText->SetInnerRML(words);
                shown->shownHint = shownHint;
            }
        }
        m_hintOpacity = MoveTowards(m_hintOpacity, isHintShown && !isHintChanging ? 1.0f : 0.0f, deltaTime / HintFadeDuration);
        SetOpacity(shown->hint, m_hintOpacity);
        SetProperty(shown->hint, "top", std::format("{:.1f}dp", m_hintTop));
    }

    void OptionsMenu::MoveSelection(int step)
    {
        // YES and NO of the question: left and right (see MenuScreen::MoveSelection).
        if (m_motion.GetPage() == MenuPage::Question)
            return;

        // KEY BINDINGS: up and down go through the whole list, scrolling it, before they leave it; coming into it from
        // above they go to its first line, from below to its last.
        const bool isInKeyList = m_motion.GetPage() == MenuPage::Controls && m_controlsTab == ControlsTab::KeyBindings;
        const bool wasInList = m_selected.has_value() && MenuItems[*m_selected].page == MenuPage::Controls &&
                               MenuItems[*m_selected].slot >= 0;
        if (isInKeyList && wasInList && IsShown() && m_motion.CanPress() && MoveAmongLines(MenuItems[*m_selected].slot, step))
            return;
        MoveAmongItems(step);
        if (isInKeyList && !wasInList && m_selected.has_value() && MenuItems[*m_selected].slot >= 0)
        {
            m_bindingScroll = step > 0 ? 0 : MaxBindingScroll;
            SelectSlot(step > 0 ? 0 : VisibleLineCount - 1);
        }
    }

    void OptionsMenu::PressSelected()
    {
        if (!IsShown() || !IsSelectedOnPage())
            return;
        // Enter on a row of options moves its value on, round from the last to the first; on the strip of the tabs it
        // chooses the next tab.
        // On a line of the keys it waits for a new key.
        const MenuItem& item = MenuItems[*m_selected];
        if (item.row >= 0 || item.slot >= 0 || item.action == ItemAction::Tabs)
        {
            if (!m_motion.CanPress())
                return;
            if (item.row >= 0)
                ChangeRow(item.page, item.row, 1, true);
            else if (item.slot >= 0)
                StartBinding(item.slot);
            else
                SwitchTab(item.page, GetTab(item.page) + 1);
            return;
        }
        PressItem(*m_selected);
    }

    void OptionsMenu::GoBack()
    {
        if (IsShown() && m_motion.CanPress())
        {
            QueueSound(MenuSound::Back);
            LeavePage(m_motion.GetPage());
        }
    }

    void OptionsMenu::ChangeSelected(int step)
    {
        // YES and NO of the question (see MenuScreen::ChangeSelected).
        if (m_motion.GetPage() == MenuPage::Question)
        {
            MenuScreen::ChangeSelected(step);
            return;
        }
        if (!IsShown() || !IsSelectedOnPage() || !m_motion.CanPress())
            return;
        const MenuItem& item = MenuItems[*m_selected];
        // On a line of the keys left and right choose its key.
        if (item.row >= 0)
            ChangeRow(item.page, item.row, step, false);
        else if (item.slot >= 0)
        {
            const int column = step > 0 ? 1 : 0;
            if (column != m_bindingColumn)
                QueueSound(MenuSound::Move);
            m_bindingColumn = column;
        }
        else if (item.action == ItemAction::Tabs)
            SwitchTab(item.page, GetTab(item.page) + step);
    }

    void OptionsMenu::SetOptions(const GameOptions& options)
    {
        m_options = options;
        m_savedOptions = options;
    }

    void OptionsMenu::SetDefaultGraphicsOptions(const GraphicsOptions& options)
    {
        m_defaultGraphics = options;
    }

    void OptionsMenu::SetDisplayResolutions(const Platform::DisplayResolutions& resolutions)
    {
        m_resolutions = resolutions;
    }

    std::optional<GameOptions> OptionsMenu::TakeChangedOptions()
    {
        if (!std::exchange(m_areOptionsChanged, false))
            return std::nullopt;
        return m_options;
    }

    bool OptionsMenu::TakeOptionsToSave()
    {
        return std::exchange(m_areOptionsToSave, false);
    }

    float OptionsMenu::GetTitleOpacity() const noexcept
    {
        return m_titleOpacity;
    }

    bool OptionsMenu::IsItemAvailable(int itemIndex) const
    {
        const MenuItem& item = MenuItems[itemIndex];
        bool isRowUsed = item.page != MenuPage::Graphics || item.row < GetGraphicsRowCount(m_tab);
        // On the Controls page the rows of the tab chosen, the lines of the keys (not the rule) on theirs.
        if (item.page == MenuPage::Controls && item.row >= 0)
            isRowUsed = item.row < GetControlsRowCount(m_controlsTab);
        else if (item.page == MenuPage::Controls && item.slot >= 0)
            isRowUsed = m_controlsTab == ControlsTab::KeyBindings && GetSlotLine(item.slot) >= 0;
        else if (item.page == MenuPage::Gameplay && item.row >= 0)
            isRowUsed = item.row < GetGameplayRowCount(m_gameplayTab);
        return item.action != ItemAction::None && isRowUsed && (item.action != ItemAction::Save || HasUnsavedOptions());
    }

    bool OptionsMenu::HasUnsavedOptions() const
    {
        return !AreSameOnScreen(m_options.display, m_savedOptions.display, m_resolutions) ||
               m_options.graphics != m_savedOptions.graphics || m_options.audio != m_savedOptions.audio ||
               m_options.controls != m_savedOptions.controls || m_options.gameplay != m_savedOptions.gameplay ||
               m_options.language != m_savedOptions.language;
    }

    void OptionsMenu::AskToSave()
    {
        // Leaving a page of options with changes asks (see LeavePage).
        if (m_motion.GetPage() != MenuPage::Question)
            GoBack();
    }

    void OptionsMenu::LeavePage(MenuPage page)
    {
        switch (page)
        {
            case MenuPage::Display:
            case MenuPage::Graphics:
            case MenuPage::Audio:
            case MenuPage::Controls:
            case MenuPage::Gameplay:
            case MenuPage::Language:
                if (HasUnsavedOptions())
                {
                    AskQuestion(page);
                }
                else
                    m_motion.GoTo(MenuPage::Options);
                break;
            // Esc on the question: back to the options, nothing decided.
            case MenuPage::Question:
                m_motion.GoTo(GetQuestionedPage());
                break;
            // BACK on the list of the sections: the options close, the menu under them comes back meanwhile.
            default:
                m_motion.GoTo(MenuPage::None);
                m_isClosing = true;
                break;
        }
    }

    const OptionsMenu::OptionsPageElements* OptionsMenu::FindOptionsPage(MenuPage page) const
    {
        return const_cast<OptionsMenu*>(this)->FindOptionsPage(page);
    }

    OptionsMenu::OptionsPageElements* OptionsMenu::FindOptionsPage(MenuPage page)
    {
        if (page == MenuPage::Display)
            return &m_optionsPages[0];
        if (page == MenuPage::Graphics)
            return &m_optionsPages[1];
        if (page == MenuPage::Audio)
            return &m_optionsPages[2];
        if (page == MenuPage::Controls)
            return &m_optionsPages[3];
        if (page == MenuPage::Gameplay)
            return &m_optionsPages[4];
        if (page == MenuPage::Language)
            return &m_optionsPages[5];
        return nullptr;
    }

    OptionRowView OptionsMenu::DescribeRow(MenuPage page, int row) const
    {
        if (page == MenuPage::Display)
            return DescribeDisplayRow(row, m_options.display, m_resolutions);
        if (page == MenuPage::Graphics)
            return DescribeGraphicsRow(m_tab, row, m_options.graphics);
        if (page == MenuPage::Audio)
            return DescribeAudioRow(row, m_options.audio);
        if (page == MenuPage::Controls)
            return DescribeControlsRow(m_controlsTab, row, m_options.controls);
        if (page == MenuPage::Gameplay)
            return DescribeGameplayRow(m_gameplayTab, row, m_options.gameplay);
        if (page == MenuPage::Language)
            return DescribeLanguageRow(row, m_options);
        return {};
    }

    void OptionsMenu::ChangeRow(MenuPage page, int row, int step, bool wraps)
    {
        bool isChanged = false;
        if (page == MenuPage::Display)
            isChanged = ChangeDisplayRow(row, step, wraps, m_options.display, m_resolutions);
        else if (page == MenuPage::Graphics)
            isChanged = ChangeGraphicsRow(m_tab, row, step, wraps, m_options.graphics);
        else if (page == MenuPage::Audio)
            isChanged = ChangeAudioRow(row, step, m_options.audio);
        else if (page == MenuPage::Controls)
            isChanged = ChangeControlsRow(m_controlsTab, row, step, wraps, m_options.controls);
        else if (page == MenuPage::Gameplay)
            isChanged = ChangeGameplayRow(m_gameplayTab, row, step, wraps, m_options.gameplay);
        else if (page == MenuPage::Language)
            isChanged = ChangeLanguageRow(row, step, wraps, m_options);
        if (!isChanged)
            return;
        m_areOptionsChanged = true;
        QueueSound(step < 0 ? MenuSound::Decrease : MenuSound::Increase);
        RowElements& parts = FindOptionsPage(page)->rows[static_cast<std::size_t>(row)];
        (step < 0 ? parts.decreaseKick : parts.increaseKick) = ArrowKickDuration;
    }

    void OptionsMenu::SetRowSteps(MenuPage page, int row, int steps)
    {
        const int stepsBefore = DescribeRow(page, row).filledSteps;
        bool isChanged = false;
        if (page == MenuPage::Display)
            isChanged = SetDisplayRowSteps(row, steps, m_options.display);
        else if (page == MenuPage::Audio)
            isChanged = SetAudioRowSteps(row, steps, m_options.audio);
        else if (page == MenuPage::Controls)
            isChanged = SetControlsRowSteps(m_controlsTab, row, steps, m_options.controls);
        if (!isChanged)
            return;
        m_areOptionsChanged = true;
        // A slider dragged ticks at every step it passes, lower to the left, like the arrows of a carousel.
        const int stepsAfter = DescribeRow(page, row).filledSteps;
        if (stepsAfter != stepsBefore)
            QueueSound(stepsAfter > stepsBefore ? MenuSound::Increase : MenuSound::Decrease);
    }

    void OptionsMenu::SetRowStepsAt(MenuPage page, int row, float mouseX)
    {
        Rml::Element* track = FindOptionsPage(page)->rows[static_cast<std::size_t>(row)].track;
        if (track == nullptr)
            return;
        // Where the mouse is along the track: 0 at its left end, 1 at its right end; the nearest of the steps.
        const float left = track->GetAbsoluteOffset(Rml::BoxArea::Border).x;
        const float width = std::max(track->GetBox().GetSize(Rml::BoxArea::Border).x, 1.0f);
        const float share = std::clamp((mouseX - left) / width, 0.0f, 1.0f);
        SetRowSteps(page, row, static_cast<int>(std::lround(share * static_cast<float>(OptionStepCount))));
    }

    void OptionsMenu::ResetOptions(MenuPage page)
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
        else if (page == MenuPage::Controls && std::exchange(m_options.controls, ControlsOptions{}) != ControlsOptions{})
            m_areOptionsChanged = true;
        else if (page == MenuPage::Gameplay && std::exchange(m_options.gameplay, GameplayOptions{}) != GameplayOptions{})
            m_areOptionsChanged = true;
        else if (page == MenuPage::Language && std::exchange(m_options.language, Language::English) != Language::English)
            m_areOptionsChanged = true;
    }

    void OptionsMenu::UpdateTabs(MenuPage page, float focus, float reveal, float deltaTime)
    {
        const std::span<Rml::Element* const> tabs = GetTabElements(page);
        const int chosenTab = GetTab(page);
        for (std::size_t index = 0; index < tabs.size(); ++index)
        {
            Rml::Element* tab = tabs[index];
            if (tab == nullptr)
                continue;
            TabMotion& motion = m_tabMotions[tab];
            if (motion.line == nullptr)
            {
                motion.line = tab->QuerySelector(".line");
                motion.marks = {tab->QuerySelector(".mark.left"), tab->QuerySelector(".mark.right")};
            }

            // Towards being under the mouse (not while a key waits) and towards being chosen.
            const bool isUnderMouse = reveal >= 1.0f && !m_waitingLine.has_value() && tab->IsPseudoClassSet("hover");
            const bool isChosen = static_cast<int>(index) == chosenTab;
            motion.hover = MoveTowards(motion.hover, isUnderMouse ? 1.0f : 0.0f,
                                       deltaTime / (isUnderMouse ? TabHoverDuration : HoverOutDuration));
            motion.chosen = MoveTowards(motion.chosen, isChosen ? 1.0f : 0.0f, deltaTime / TabChooseDuration);
            const float hover = Ease(motion.hover);
            const float chosen = Ease(motion.chosen);

            // The name grows under the mouse, or chosen while the keyboard is on the strip.
            const float growth = std::max(hover, isChosen ? focus : 0.0f);
            SetProperty(tab, "transform", std::format("scale({:.3f})", 1.0f + HoverGrowth * growth));
            SetProperty(tab, "color",
                        ToRCSSColor(glm::mix(glm::mix(TabRestColor, TabHoverColor, hover), TabChosenColor, chosen)));

            // The line: as long as the mouse has grown it, on to the whole width as it is chosen; centered under the name.
            const float width = glm::mix(TabHoverLineWidth * hover, TabChosenLineWidth, chosen);
            SetProperty(motion.line, "width", std::format("{:.1f}dp", width));
            SetProperty(motion.line, "left", std::format("{:.1f}dp", (TabWidth - width) * 0.5f));
            SetProperty(motion.line, "top", std::format("{:.1f}dp", glm::mix(53.0f, 52.0f, chosen)));
            SetProperty(motion.line, "height", std::format("{:.1f}dp", glm::mix(3.0f, 5.0f, chosen)));
            SetProperty(motion.line, "background-color", ToRCSSColor(glm::mix(TabLineColor, TabGoldColor, chosen)));
            for (Rml::Element* mark : motion.marks)
                SetOpacity(mark, chosen);
        }
    }

    void OptionsMenu::ChooseTab(MenuPage page, int tab)
    {
        if (page == MenuPage::Graphics)
        {
            m_tab = static_cast<GraphicsTab>((tab % GraphicsTabCount + GraphicsTabCount) % GraphicsTabCount);
            return;
        }
        if (page == MenuPage::Gameplay)
        {
            m_gameplayTab = static_cast<GameplayTab>((tab % GameplayTabCount + GameplayTabCount) % GameplayTabCount);
            return;
        }
        // The Controls page: another tab starts the list of the keys from its top.
        const auto chosen = static_cast<ControlsTab>((tab % ControlsTabCount + ControlsTabCount) % ControlsTabCount);
        if (chosen != m_controlsTab)
        {
            m_bindingScroll = 0;
            m_bindingColumn = 0;
        }
        m_controlsTab = chosen;
    }

    void OptionsMenu::SwitchTab(MenuPage page, int tab)
    {
        const int tabBefore = GetTab(page);
        ChooseTab(page, tab);
        // Round from the last tab to the first is still a step on.
        if (GetTab(page) != tabBefore)
            QueueSound(tab > tabBefore ? MenuSound::Increase : MenuSound::Decrease);
    }

    int OptionsMenu::GetTab(MenuPage page) const
    {
        if (page == MenuPage::Graphics)
            return static_cast<int>(m_tab);
        if (page == MenuPage::Gameplay)
            return static_cast<int>(m_gameplayTab);
        return static_cast<int>(m_controlsTab);
    }

    std::span<Rml::Element* const> OptionsMenu::GetTabElements(MenuPage page) const
    {
        if (page == MenuPage::Graphics)
            return m_tabs;
        if (page == MenuPage::Controls)
            return m_controlsTabs;
        if (page == MenuPage::Gameplay)
            return m_gameplayTabs;
        return {};
    }

    int OptionsMenu::GetSlotLine(int slot) const
    {
        return GetEntryLine(m_bindingScroll + slot);
    }

    void OptionsMenu::SelectSlot(int slot)
    {
        for (int index = 0; index < static_cast<int>(std::size(MenuItems)); ++index)
            if (MenuItems[index].slot == slot)
                Select(index, false);
    }

    bool OptionsMenu::MoveAmongLines(int slot, int step)
    {
        // The next entry that way, over the rule; past the ends the selection leaves the list.
        int entry = m_bindingScroll + slot + step;
        if (GetEntryLine(entry) < 0)
            entry += step;
        if (GetEntryLine(entry) < 0)
            return false;
        // The window scrolls so the entry is in it.
        if (entry < m_bindingScroll)
            m_bindingScroll = entry;
        else if (entry >= m_bindingScroll + VisibleLineCount)
            m_bindingScroll = entry - VisibleLineCount + 1;
        // At the edge of the window the list moves under the selection: the same slot, but another line, so a step too.
        const int newSlot = entry - m_bindingScroll;
        if (newSlot == slot)
            QueueSound(MenuSound::Move);
        SelectSlot(newSlot);
        return true;
    }

    void OptionsMenu::StartBinding(int slot)
    {
        const int line = GetSlotLine(slot);
        if (line < 0 || IsBindingLineFixed(line))
            return;
        QueueSound(MenuSound::Press);
        m_waitingLine = line;
        m_isWaitingFresh = true;
        m_takenShake = 0.0f;
    }

    bool OptionsMenu::IsWaitingForInput() const noexcept
    {
        return m_waitingLine.has_value();
    }

    void OptionsMenu::BindInput(const BoundInput& input)
    {
        // The press that started the waiting (or the click) is not the key.
        if (!m_waitingLine.has_value() || m_isWaitingFresh)
            return;

        // A key another action has (or one the game keeps): refused, the cap shakes red, the words under the list say
        // whose it is; the line goes on waiting.
        const int line = *m_waitingLine;
        if (const std::optional<std::string_view> owner =
                FindInputOwner(line, m_bindingColumn, input, m_options.controls.keys))
        {
            m_takenShake = TakenShakeDuration;
            m_noticeTime = NoticeDuration;
            if (m_notice != nullptr)
                m_notice->SetInnerRML(std::format("{} IS ALREADY ON {}", NameInput(input), *owner));
            return;
        }
        if (SetBoundInput(line, m_bindingColumn, input, m_options.controls.keys))
            m_areOptionsChanged = true;
        m_waitingLine.reset();
        // The button of the mouse is let go over the menu: that click is not a click on it.
        if (std::holds_alternative<Input::MouseButton>(input))
            m_isClickSwallowed = true;
    }

    void OptionsMenu::CancelBinding()
    {
        m_waitingLine.reset();
    }

    void OptionsMenu::ClearSelectedBinding()
    {
        if (m_waitingLine.has_value() || !IsSelectedOnPage())
            return;
        const int slot = MenuItems[*m_selected].slot;
        if (slot >= 0 && SetBoundInput(GetSlotLine(slot), m_bindingColumn, std::monostate(), m_options.controls.keys))
            m_areOptionsChanged = true;
    }

    void OptionsMenu::Scroll(float notches)
    {
        if (!IsShown() || m_motion.GetPage() != MenuPage::Controls || m_controlsTab != ControlsTab::KeyBindings ||
            m_waitingLine.has_value())
        {
            m_wheelLeft = 0.0f;
            return;
        }
        // Whole notches, the rest kept for the next ones (a precise wheel gives fractions). Up scrolls up.
        m_wheelLeft += notches;
        const float whole = std::trunc(m_wheelLeft);
        m_wheelLeft -= whole;
        const int oldScroll = m_bindingScroll;
        m_bindingScroll = std::clamp(m_bindingScroll - static_cast<int>(whole), 0, MaxBindingScroll);
        if (m_bindingScroll == oldScroll || !m_selected.has_value() || MenuItems[*m_selected].slot < 0)
            return;

        // The selected line moves with the list while it is in the window; at its edge the selection stays there.
        const int entry = oldScroll + MenuItems[*m_selected].slot;
        int slot = std::clamp(entry - m_bindingScroll, 0, VisibleLineCount - 1);
        if (GetSlotLine(slot) < 0)
            slot += slot == 0 ? 1 : -1;
        SelectSlot(slot);
    }

    void OptionsMenu::SetMouseHeld(bool isHeld)
    {
        if (!isHeld)
            m_isClickSwallowed = false;
    }

    void OptionsMenu::SetGamepad(const Input::Gamepad& gamepad)
    {
        m_gamepad = gamepad;
    }

    void OptionsMenu::UpdateBindings(float deltaTime)
    {
        m_isWaitingFresh = false;
        m_takenShake = std::max(m_takenShake - deltaTime, 0.0f);
        m_noticeTime = std::max(m_noticeTime - deltaTime, 0.0f);
        SetOpacity(m_notice, std::min(m_noticeTime / NoticeFadeDuration, 1.0f));

        const std::optional<int> selectedSlot =
            m_selected.has_value() && MenuItems[*m_selected].slot >= 0 ? std::optional(MenuItems[*m_selected].slot)
                                                                       : std::nullopt;
        for (std::size_t slot = 0; slot < m_bindingLines.size(); ++slot)
        {
            BindingLineElements& parts = m_bindingLines[slot];
            const int line = GetSlotLine(static_cast<int>(slot));
            const bool isRule = line < 0;
            const bool isFixed = IsBindingLineFixed(line);
            SetProperty(parts.rule, "display", isRule ? "flex" : "none");
            SetProperty(parts.name, "display", isRule ? "none" : "block");
            if (parts.name != nullptr)
                parts.name->GetParentNode()->SetClass("fixed", isFixed);
            const std::string name(GetBindingLineName(line));
            if (!isRule && parts.name != nullptr && name != parts.shownName)
            {
                parts.name->SetInnerRML(name);
                parts.shownName = name;
            }

            for (std::size_t column = 0; column < parts.keys.size(); ++column)
            {
                KeyCapElements& key = parts.keys[column];
                const int columnIndex = static_cast<int>(column);
                // A fixed line has one key, in the first column; the second one is kept, empty, for the layout.
                SetProperty(key.cell, "display", isRule ? "none" : "flex");
                SetVisible(key.cell, !isFixed || column == 0);
                if (isRule || key.cap == nullptr)
                    continue;

                const bool isWaiting = m_waitingLine == line && m_bindingColumn == columnIndex;
                const bool isTaken = isWaiting && m_takenShake > 0.0f;
                const BoundInput input = GetBoundInput(line, columnIndex, m_options.controls.keys);
                InputLabel label;
                if (isFixed)
                    label.text = column == 0 ? GetFixedLineKeys(line) : "";
                else if (isWaiting)
                    label.text = "PRESS A KEY...";
                else
                    label = DescribeInput(input);
                if (label.text != key.shownLabel && key.label != nullptr)
                {
                    key.label->SetInnerRML(label.text);
                    key.shownLabel = label.text;
                }
                SetProperty(key.mouse, "display", label.mouse.empty() ? "none" : "inline-block");
                if (!label.mouse.empty() && label.mouse != key.shownMouse && key.mouse != nullptr)
                {
                    key.mouse->SetAttribute("src", Rml::String(label.mouse));
                    key.shownMouse = label.mouse;
                }

                const bool isEmpty = !isFixed && !isWaiting && std::holds_alternative<std::monostate>(input);
                key.cap->SetClass("empty", isEmpty);
                const bool isChosen = !isFixed && selectedSlot == static_cast<int>(slot) && m_bindingColumn == columnIndex;
                key.cap->SetClass("chosen", isChosen);
                key.cap->SetClass("wait", isWaiting && !isTaken);
                key.cap->SetClass("taken", isTaken);

                // The shake of a key refused: side to side, smaller and smaller, four times over (a sine under a falling
                // line: at the start 7 dp, at the end nothing).
                const float gone = 1.0f - m_takenShake / TakenShakeDuration;
                const float offset = isTaken ? TakenShakeDistance * std::sin(gone * 4.0f * 3.14159265f) * (1.0f - gone) : 0.0f;
                SetProperty(key.cap, "transform", std::format("translateX({:.2f}dp)", offset));
            }
        }

        // The thumb of the scroll: as long as the share of the list seen, as far down as the share of the scroll.
        const float thumbHeight = ScrollRailHeight * VisibleLineCount / BindingEntryCount;
        const float thumbTop = (ScrollRailHeight - thumbHeight) * static_cast<float>(m_bindingScroll) / MaxBindingScroll;
        SetProperty(m_scrollThumb, "height", std::format("{:.1f}dp", thumbHeight));
        SetProperty(m_scrollThumb, "top", std::format("{:.1f}dp", thumbTop));
        SetOpacity(m_moreUp, m_bindingScroll > 0 ? 1.0f : 0.2f);
        SetOpacity(m_moreDown, m_bindingScroll < MaxBindingScroll ? 1.0f : 0.2f);
    }

    void OptionsMenu::SaveOptions()
    {
        m_savedOptions = m_options;
        m_areOptionsToSave = true;
    }

    void OptionsMenu::DiscardOptions()
    {
        m_options = m_savedOptions;
        m_areOptionsChanged = true;
    }

    void OptionsMenu::ProcessEvent(Rml::Event& event)
    {
        // A slider held is let go wherever the button is released, whatever else happens.
        if (event.GetId() == Rml::EventId::Mouseup)
        {
            m_draggedSlider.reset();
            return;
        }

        // No click while a key waits (a button of the mouse is the key then), nor the one letting go of the button bound.
        if (m_waitingLine.has_value() || m_isClickSwallowed)
            return;

        // A slider held follows the mouse until the button is let go, wherever the mouse is.
        if (event.GetId() == Rml::EventId::Mousemove)
        {
            if (m_draggedSlider.has_value() && m_draggedSlider->page == m_motion.GetPage())
                SetRowStepsAt(m_draggedSlider->page, m_draggedSlider->row, event.GetParameter("mouse_x", 0.0f));
            return;
        }

        MenuScreen::ProcessEvent(event);
    }

    void OptionsMenu::ProcessItemEvent(int index, Rml::Event& event)
    {
        const MenuItem& item = MenuItems[index];
        // A press: only one on the track of a slider does something (takes hold of it, and moves it there at once);
        // the rest waits for the click.
        if (event.GetId() == Rml::EventId::Mousedown)
        {
            if (item.row >= 0 && IsInside(event.GetTargetElement(),
                                          FindOptionsPage(item.page)->rows[static_cast<std::size_t>(item.row)].track))
            {
                Select(index, true);
                m_draggedSlider = DraggedSlider{.page = item.page, .row = item.row};
                SetRowStepsAt(item.page, item.row, event.GetParameter("mouse_x", 0.0f));
            }
            return;
        }
        Select(index, true);

        // The strip of the tabs: the tab clicked (the tab or a part of it, its text or its marks).
        if (item.action == ItemAction::Tabs)
        {
            const std::span<Rml::Element* const> tabs = GetTabElements(item.page);
            for (Rml::Element* target = event.GetTargetElement(); target != nullptr; target = target->GetParentNode())
                if (const auto tab = std::ranges::find(tabs, target); tab != tabs.end())
                {
                    SwitchTab(item.page, static_cast<int>(tab - tabs.begin()));
                    break;
                }
            return;
        }

        // A line of the keys: the key clicked (or the one chosen, for a click beside them) waits for a new key.
        if (item.slot >= 0)
        {
            const BindingLineElements& line = m_bindingLines[static_cast<std::size_t>(item.slot)];
            for (Rml::Element* target = event.GetTargetElement(); target != nullptr; target = target->GetParentNode())
                for (std::size_t column = 0; column < line.keys.size(); ++column)
                    if (target == line.keys[column].cap)
                        m_bindingColumn = static_cast<int>(column);
            StartBinding(item.slot);
            return;
        }
        if (item.row < 0)
        {
            PressWithSound(index);
            return;
        }

        // A row of options: what in it was clicked. An arrow moves the value a step; the track of a slider was set
        // already by the press (see above); elsewhere in the carousel, its left half a step back and its right half a
        // step on (an arrow is small: a click just beside it must not go the other way); the name moves it on like
        // Enter.
        const RowElements& parts = FindOptionsPage(item.page)->rows[static_cast<std::size_t>(item.row)];
        Rml::Element* target = event.GetTargetElement();
        Rml::Element* carousel = parts.decrease != nullptr ? parts.decrease->GetParentNode() : nullptr;
        if (target == parts.decrease || target == parts.increase)
            ChangeRow(item.page, item.row, target == parts.decrease ? -1 : 1, false);
        else if (IsInside(target, parts.track))
            return;
        else if (IsInside(target, carousel))
        {
            // The middle of the carousel on the screen, against where the mouse was (pixels from the left).
            const float middle = carousel->GetAbsoluteOffset(Rml::BoxArea::Border).x +
                                 carousel->GetBox().GetSize(Rml::BoxArea::Border).x * 0.5f;
            const float mouseX = event.GetParameter("mouse_x", middle);
            ChangeRow(item.page, item.row, mouseX < middle ? -1 : 1, false);
        }
        else
            ChangeRow(item.page, item.row, 1, true);
    }

    void OptionsMenu::Act(int itemIndex)
    {
        switch (MenuItems[itemIndex].action)
        {
            case ItemAction::OpenDisplay:
                m_motion.GoTo(MenuPage::Display);
                break;
            case ItemAction::OpenGraphics:
                ChooseTab(MenuPage::Graphics, 0);
                m_motion.GoTo(MenuPage::Graphics);
                break;
            case ItemAction::OpenControls:
                ChooseTab(MenuPage::Controls, 0);
                m_motion.GoTo(MenuPage::Controls);
                break;
            case ItemAction::OpenGameplay:
                ChooseTab(MenuPage::Gameplay, 0);
                m_motion.GoTo(MenuPage::Gameplay);
                break;
            case ItemAction::OpenLanguage:
                m_motion.GoTo(MenuPage::Language);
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
            case ItemAction::Binding:
                break;
            case ItemAction::None:
                break;
        }
    }

    void OptionsMenu::ShowHintPicture(OptionsPageElements& page, std::string_view row,
                                      const std::optional<OptionPicture>& picture)
    {
        const std::string image = picture.has_value() ? picture->image : std::string();
        if (page.hintPicture == nullptr || page.hintValues == nullptr || page.hint == nullptr)
            return;

        // The names under the picture on their own: two values may share a picture (V-SYNC: ADAPTIVE looks like ON), and
        // two rows as well (RENDER SCALE at 100% and ANTI-ALIASING, both with FSR 3.1).
        std::string values;
        if (picture.has_value())
            for (std::size_t index = 0; index < picture->values.size(); ++index)
                values += std::format("<span class=\"{}\">{}</span>", index == picture->chosen ? "chosen" : "value",
                                      picture->values[index]);
        if (picture.has_value() && values != page.shownValues)
        {
            page.hintValues->SetInnerRML(values);
            page.shownValues = values;
        }

        if (image == page.shownPicture)
            return;
        page.shownPicture = image;
        page.hint->SetClass("large", picture.has_value());
        if (!picture.has_value())
            return;

        // RmlUi keeps every image it has loaded. The pictures of one row stay, so going back and forth between its values is
        // instant; those of the row before are given back: all of them together would take some 150 MB of video memory.
        if (page.pictureRow != row)
        {
            for (const std::string& loaded : page.loadedPictures)
                Rml::ReleaseTexture(loaded);
            page.loadedPictures.clear();
            page.pictureRow = row;
        }
        page.hintPicture->SetAttribute("src", image);
        page.loadedPictures.push_back("UI/" + image);
    }
}
