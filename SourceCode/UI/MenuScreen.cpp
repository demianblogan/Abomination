#include "UI/MenuScreen.h"

#include "Core/Logging/Log.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>
#include <glm/common.hpp>

#include <algorithm>
#include <format>

namespace Abomination::UI
{
    namespace
    {
        // The colors of an item: at rest, under the mouse, and grey (not available).
        constexpr glm::vec4 RestColor{0.784f, 0.761f, 0.706f, 1.0f};
        constexpr glm::vec4 LitColor{1.0f, 1.0f, 1.0f, 1.0f};
        constexpr glm::vec4 GreyColor{0.431f, 0.424f, 0.400f, 1.0f};

        // How fast the light of an item rises under the mouse (seconds for the whole way; it falls in HoverOutDuration).
        constexpr float HoverInDuration = 0.12f;

        // How much an item grows at the top of its pulse (under the mouse: HoverGrowth).
        constexpr float PulseGrowth = 0.08f;
    }

    MenuScreen::~MenuScreen()
    {
        // The document is destroyed by RmlUi itself when it shuts down (GameUI::Destroy); by then the listener is gone,
        // and a document never calls a listener while it is being destroyed. So nothing is removed here.
    }

    bool MenuScreen::LoadDocument(Rml::Context& context, const std::string& documentPath, std::span<const MenuItemInfo> items,
                                  std::span<const std::pair<MenuPage, std::string_view>> pages)
    {
        m_items = items;
        m_elements.assign(items.size(), nullptr);
        m_hovers.assign(items.size(), 0.0f);
        m_wereHovered.assign(items.size(), false);
        m_document = context.LoadDocument(documentPath);
        if (m_document == nullptr)
        {
            Core::Log::Write(Core::LogCategory::UI, Core::LogLevel::Warning, "Menu not loaded: {}", documentPath);
            return false;
        }

        for (const auto& [page, id] : pages)
            m_pages.emplace_back(page, m_document->GetElementById(Rml::String(id)));
        m_questionShade = m_document->GetElementById("warning-shade");

        // Every available item reports its clicks to the menu. A click is the press and the release of the button over
        // the same element, as in any interface; a press is reported too (a slider of the options is held by it). The
        // others are grey and let the mouse through (see Menu.rcss).
        for (std::size_t index = 0; index < items.size(); ++index)
        {
            Rml::Element* element = m_document->GetElementById(Rml::String(items[index].id));
            m_elements[index] = element;
            if (element == nullptr)
                continue;
            element->SetClass("grey", !items[index].isAvailable);
            if (items[index].isAvailable)
            {
                element->AddEventListener(Rml::EventId::Click, this);
                element->AddEventListener(Rml::EventId::Mousedown, this);
            }
        }
        return true;
    }

    bool MenuScreen::IsShown() const noexcept
    {
        return m_isShown;
    }

    void MenuScreen::PullToFront()
    {
        if (m_document != nullptr)
            m_document->PullToFront();
    }

    void MenuScreen::Show(MenuPage firstPage, float firstDelay, float stagger)
    {
        m_motion.Start(firstPage, firstDelay, stagger);
        std::ranges::fill(m_hovers, 0.0f);
        std::ranges::fill(m_wereHovered, false);
        m_selected.reset();
        m_selectionPage = firstPage;
        m_isQuestionedPageKept = false;
        m_isShown = true;
        if (m_document != nullptr)
            UI::SetShown(*m_document, true);
    }

    void MenuScreen::Hide()
    {
        m_isShown = false;
        if (m_document != nullptr)
            UI::SetShown(*m_document, false);
    }

    void MenuScreen::UpdateItems(float deltaTime)
    {
        if (!m_isShown || m_document == nullptr)
            return;

        m_motion.Update(deltaTime);
        if (const std::optional<int> pressed = m_motion.TakePressed())
        {
            // The press is of a place on the page; the item is the one in that place.
            for (int index = 0; index < GetItemCount(); ++index)
                if (m_items[static_cast<std::size_t>(index)].page == m_motion.GetPage() && FindPlaceOnPage(index) == *pressed)
                    Act(index);
        }
        // Acting may have hidden the menu (the options closing).
        if (!m_isShown)
            return;

        const MenuPage page = m_motion.GetPage();
        const std::optional<MenuPage> keptPage = GetKeptPage();
        for (const auto& [pageOfElement, element] : m_pages)
            SetProperty(element, "display", pageOfElement == page || pageOfElement == keptPage ? "block" : "none");

        // A new page: nothing selected, or the item the menu selects first on it.
        if (page != m_selectionPage)
        {
            m_selectionPage = page;
            std::ranges::fill(m_wereHovered, false);
            // Silently: the page came with the sound of the press that brought it.
            m_selected = FindFirstSelected(page);
            m_isSelectedByMouse = false;
        }

        for (int index = 0; index < GetItemCount(); ++index)
        {
            const auto slot = static_cast<std::size_t>(index);
            Rml::Element* element = m_elements[slot];
            const MenuItemInfo& item = m_items[slot];
            if (element != nullptr)
                element->SetClass("grey", !IsItemAvailable(index));
            if (element == nullptr || item.page != page)
            {
                m_hovers[slot] = 0.0f;
                // The page kept under another one: seen, still.
                if (element != nullptr && item.page == keptPage)
                    SetOpacity(element, 1.0f);
                continue;
            }

            // The mouse selects an item when it comes onto it (once it has fully appeared), and lets go of an item it
            // selected when it leaves it; not while the menu says it may not (a line of the keys waiting stays selected).
            const int place = FindPlaceOnPage(index);
            const float reveal = m_motion.GetReveal(place);
            const bool isHovered = IsItemAvailable(index) && reveal >= 1.0f && element->IsPseudoClassSet("hover");
            const bool canMouseSelect = CanMouseSelect();
            if (canMouseSelect && isHovered && !m_wereHovered[slot] && m_motion.CanPress())
                Select(index, true);
            else if (canMouseSelect && !isHovered && m_wereHovered[slot] && m_selected == index && m_isSelectedByMouse)
                Select(std::nullopt, true);
            m_wereHovered[slot] = isHovered;

            // The selected item is lit, but not while the page changes; the light rises faster than it falls.
            const bool isLit = m_selected == index && reveal >= 1.0f &&
                               (m_motion.CanPress() || m_motion.GetPulse(place) > 0.0f);
            const float step = isLit ? deltaTime / HoverInDuration : -deltaTime / HoverOutDuration;
            m_hovers[slot] = std::clamp(m_hovers[slot] + step, 0.0f, 1.0f);

            const float hover = m_hovers[slot];
            const float scale = 1.0f + HoverGrowth * hover + PulseGrowth * m_motion.GetPulse(place);
            const glm::vec4 color =
                IsItemAvailable(index) && !IsItemDimmed(index) ? glm::mix(RestColor, LitColor, hover) : GreyColor;
            // Back from a page over it, the kept page is seen at once, not appearing anew.
            SetOpacity(element, keptPage.has_value() ? 1.0f : reveal);
            if (Rml::Element* growing = FindGrowingPart(index, hover, reveal, deltaTime))
                SetProperty(growing, "transform", std::format("scale({:.3f})", scale));
            SetProperty(element, "color", ToRCSSColor(color));
            element->SetClass("selected", m_selected == index);
        }

        // The question comes in with its first item (YES), darkening everything under it, and goes out with it. The page
        // under it is kept from when it gives way to the question until it has fully appeared again after it, or another
        // page comes; leaving for another page, it fades out with the question.
        const std::optional<MenuPage> nextPage = m_motion.GetNextPage();
        const float questionReveal = page == MenuPage::Question ? m_motion.GetReveal(0) : 0.0f;
        SetOpacity(m_questionShade, questionReveal);
        SetOpacity(GetPageElement(MenuPage::Question), questionReveal);
        if (page == MenuPage::Question || nextPage == MenuPage::Question)
            m_isQuestionedPageKept = true;
        else if (page != m_questionedPage || m_motion.GetReveal(FindLastPlace(page)) >= 1.0f)
            m_isQuestionedPageKept = false;
        const bool isLeavingQuestion =
            page == MenuPage::Question && nextPage.has_value() && *nextPage != m_questionedPage;
        SetOpacity(GetPageElement(m_questionedPage), isLeavingQuestion ? questionReveal : 1.0f);

        UpdatePage(deltaTime);
    }

    void MenuScreen::MoveSelection(int step)
    {
        // YES and NO of a question stand side by side: only left and right go between them (see ChangeSelected).
        if (m_motion.GetPage() != MenuPage::Question)
            MoveAmongItems(step);
    }

    void MenuScreen::MoveAmongItems(int step)
    {
        if (!m_isShown || !m_motion.CanPress())
            return;

        // The available items of the page, from the top.
        std::vector<int> items;
        for (int index = 0; index < GetItemCount(); ++index)
            if (m_items[static_cast<std::size_t>(index)].page == m_motion.GetPage() && IsItemAvailable(index))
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

    void MenuScreen::KeepSelection()
    {
        // Not while the page changes: the page to come selects anew (see UpdateItems).
        if (!m_isShown || !m_motion.CanPress())
            return;
        m_isSelectedByMouse = false;
        if (IsSelectedOnPage())
            return;
        for (int index = 0; index < GetItemCount(); ++index)
            if (GetItem(index).page == m_motion.GetPage() && IsItemAvailable(index))
            {
                // Silently, as on a page that selects its first item itself.
                m_selected = index;
                return;
            }
    }

    void MenuScreen::PressSelected()
    {
        if (m_isShown && IsSelectedOnPage())
            PressItem(*m_selected);
    }

    void MenuScreen::PressItem(int itemIndex)
    {
        if (!IsItemAvailable(itemIndex))
            return;
        if (m_motion.GetReveal(FindPlaceOnPage(itemIndex)) >= 1.0f)
            PressWithSound(itemIndex);
    }

    void MenuScreen::PressWithSound(int itemIndex)
    {
        if (!m_motion.CanPress())
            return;
        QueueSound(IsBackItem(itemIndex) ? MenuSound::Back : MenuSound::Press);
        m_motion.Press(FindPlaceOnPage(itemIndex));
    }

    void MenuScreen::QueueSound(MenuSound sound)
    {
        m_sounds.push_back(sound);
    }

    std::vector<MenuSound> MenuScreen::TakeSounds()
    {
        return std::exchange(m_sounds, {});
    }

    bool MenuScreen::IsBackItem(int itemIndex) const
    {
        const std::string_view id = GetItem(itemIndex).id;
        return id == "back" || id.ends_with("-back");
    }

    void MenuScreen::ChangeSelected(int step)
    {
        // YES and NO of a question stand side by side: the arrows left and right go between them, also from nothing
        // selected.
        if (m_motion.GetPage() == MenuPage::Question)
            MoveAmongItems(step);
    }

    void MenuScreen::AskQuestion(MenuPage pageUnder)
    {
        m_questionedPage = pageUnder;
        m_motion.GoTo(MenuPage::Question);
    }

    MenuPage MenuScreen::GetQuestionedPage() const noexcept
    {
        return m_questionedPage;
    }

    void MenuScreen::Select(std::optional<int> itemIndex, bool isByMouse)
    {
        // Another item lit; the mouse leaving an item (nothing selected) is silent.
        if (itemIndex.has_value() && itemIndex != m_selected)
            QueueSound(MenuSound::Move);
        m_selected = itemIndex;
        m_isSelectedByMouse = isByMouse;
    }

    int MenuScreen::GetItemCount() const noexcept
    {
        return static_cast<int>(m_items.size());
    }

    const MenuItemInfo& MenuScreen::GetItem(int itemIndex) const
    {
        return m_items[static_cast<std::size_t>(itemIndex)];
    }

    int MenuScreen::FindItem(std::string_view id) const
    {
        for (int index = 0; index < GetItemCount(); ++index)
            if (m_items[static_cast<std::size_t>(index)].id == id)
                return index;
        return 0;
    }

    int MenuScreen::FindPlaceOnPage(int itemIndex) const
    {
        int place = 0;
        for (int index = 0; index < itemIndex; ++index)
            if (m_items[static_cast<std::size_t>(index)].page == GetItem(itemIndex).page)
                ++place;
        return place;
    }

    int MenuScreen::FindLastPlace(MenuPage page) const
    {
        int count = 0;
        for (const MenuItemInfo& item : m_items)
            if (item.page == page)
                ++count;
        return count - 1;
    }

    Rml::Element* MenuScreen::GetItemElement(int itemIndex) const
    {
        return m_elements[static_cast<std::size_t>(itemIndex)];
    }

    Rml::Element* MenuScreen::GetPageElement(MenuPage page) const
    {
        for (const auto& [pageOfElement, element] : m_pages)
            if (pageOfElement == page)
                return element;
        return nullptr;
    }

    bool MenuScreen::IsSelectedOnPage() const
    {
        return m_selected.has_value() && GetItem(*m_selected).page == m_motion.GetPage();
    }

    bool MenuScreen::IsItemAvailable(int itemIndex) const
    {
        return GetItem(itemIndex).isAvailable;
    }

    bool MenuScreen::IsItemDimmed(int /*itemIndex*/) const
    {
        return false;
    }

    Rml::Element* MenuScreen::FindGrowingPart(int itemIndex, float /*hover*/, float /*reveal*/, float /*deltaTime*/)
    {
        return GetItemElement(itemIndex);
    }

    bool MenuScreen::CanMouseSelect() const
    {
        return true;
    }

    std::optional<int> MenuScreen::FindFirstSelected(MenuPage page) const
    {
        // NO on a question, so a quick Enter loses nothing.
        if (page == MenuPage::Question)
            return FindItem("warning-no");
        return std::nullopt;
    }

    bool MenuScreen::HasFog(int itemIndex) const
    {
        // No fog on a question: its frame is behind its answers (they are marked instead, see Menu.rcss).
        return m_items[static_cast<std::size_t>(itemIndex)].page != MenuPage::Question;
    }

    std::optional<MenuPage> MenuScreen::GetKeptPage() const
    {
        return m_isQuestionedPageKept ? std::optional(m_questionedPage) : std::nullopt;
    }

    void MenuScreen::UpdatePage(float /*deltaTime*/)
    {
    }

    std::vector<MenuFog> MenuScreen::GetFogs() const
    {
        std::vector<MenuFog> fogs;
        if (!m_isShown)
            return fogs;
        for (int index = 0; index < GetItemCount(); ++index)
        {
            const auto slot = static_cast<std::size_t>(index);
            Rml::Element* element = m_elements[slot];
            if (element == nullptr || m_hovers[slot] <= 0.0f || m_items[slot].page != m_motion.GetPage() || !HasFog(index))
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

    void MenuScreen::ProcessEvent(Rml::Event& event)
    {
        // Only an item of the page shown, once it has fully appeared, and when nothing else is happening.
        const Rml::String& id = event.GetCurrentElement()->GetId();
        for (int index = 0; index < GetItemCount(); ++index)
        {
            const MenuItemInfo& item = GetItem(index);
            if (id == item.id && item.page == m_motion.GetPage() && m_motion.GetReveal(FindPlaceOnPage(index)) >= 1.0f &&
                m_motion.CanPress())
                ProcessItemEvent(index, event);
        }
    }

    void MenuScreen::ProcessItemEvent(int itemIndex, Rml::Event& event)
    {
        if (event.GetId() != Rml::EventId::Click)
            return;
        Select(itemIndex, true);
        PressWithSound(itemIndex);
    }

    float MenuScreen::MoveTowards(float value, float target, float step)
    {
        return value < target ? std::min(value + step, target) : std::max(value - step, target);
    }
}
