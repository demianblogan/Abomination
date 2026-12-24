#include "UI/LettersMenu.h"

#include "UI/LetterText.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>
#include <glm/common.hpp>

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // The items of the document (see MenuScreen) and its pages.
        // First the letters, in the order of the journal ("letter-23": episode 2, level 3), so the number of an item is the
        // number of the letter.
        constexpr MenuItemInfo MenuItems[] = {
            {"letter-11", MenuPage::Letters},
            {"letter-12", MenuPage::Letters},
            {"letter-13", MenuPage::Letters},
            {"letter-14", MenuPage::Letters},
            {"letter-21", MenuPage::Letters},
            {"letter-22", MenuPage::Letters},
            {"letter-23", MenuPage::Letters},
            {"letter-24", MenuPage::Letters},
            {"letter-31", MenuPage::Letters},
            {"letter-32", MenuPage::Letters},
            {"letter-33", MenuPage::Letters},
            {"letter-34", MenuPage::Letters},
            {"letter-41", MenuPage::Letters},
            {"letter-42", MenuPage::Letters},
            {"letter-43", MenuPage::Letters},
            {"letter-44", MenuPage::Letters},
            {"letters-back", MenuPage::Letters},
            {"letter-back", MenuPage::Letter},
        };
        static_assert(std::size(MenuItems) == JournalLetterCount + 2);

        constexpr std::pair<MenuPage, std::string_view> Pages[] = {
            {MenuPage::Letters, "letters-page"},
            {MenuPage::Letter, "letter-page"},
        };

        // The dark behind the letter, as fast as behind the pause menu.
        constexpr float DarkeningDuration = 0.2f;

        // The journal: its items appear after this, one quickly after another (there are seventeen of them).
        constexpr float JournalDelay = 0.1f;
        constexpr float JournalStagger = 0.015f;

        // What stands for a name the player does not know yet.
        constexpr std::string_view UnknownName = "...";

        // The sheet flies in over this time, from this share of its size and this much turned (degrees); it is seen from
        // the first part of the flight on. Then the text: it begins TextDelay after the sheet does. BACK with it.
        constexpr float FlightDuration = 0.4f;
        constexpr float FlightStartScale = 0.12f;
        constexpr float FlightStartAngle = -6.0f;
        constexpr float SheetFadeDuration = 0.1f;
        constexpr float TextDelay = 0.3f;
        constexpr float TextFadeDuration = 0.3f;

        // The middle of an element on the screen (pixels), as it is laid out, without its transform.
        glm::vec2 FindMiddle(Rml::Element& element)
        {
            const Rml::Vector2f corner = element.GetAbsoluteOffset(Rml::BoxArea::Border);
            const Rml::Vector2f size = element.GetBox().GetSize(Rml::BoxArea::Border);
            return {corner.x + size.x * 0.5f, corner.y + size.y * 0.5f};
        }

        // Writes a name into an element, or "..." for one not known.
        void WriteName(Rml::Element* element, const std::string& name)
        {
            if (element != nullptr)
                element->SetInnerRML(name.empty() ? std::string(UnknownName) : Rml::StringUtilities::EncodeRml(name));
        }

        // 0..1 with soft ends (smoothstep), from the time of something that lasts duration.
        float Ease(float time, float duration)
        {
            const float t = std::clamp(time / duration, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }
    }

    std::unique_ptr<LettersMenu> LettersMenu::Load(Rml::Context& context, const std::string& documentPath)
    {
        // The constructor is private, so not std::make_unique.
        std::unique_ptr<LettersMenu> menu(new LettersMenu());
        if (menu->LoadDocument(context, documentPath, MenuItems, Pages))
        {
            Rml::ElementDocument& document = *menu->m_document;
            menu->m_sheet = document.GetElementById("letter-sheet");
            menu->m_text = document.GetElementById("letter-text");
            menu->m_title = document.GetElementById("letters-title");
            for (std::size_t row = 0; row < menu->m_rows.size(); ++row)
                menu->m_rows[row] = document.GetElementById(std::format("episode-{}", row + 1));
            for (std::size_t letter = 0; letter < menu->m_icons.size(); ++letter)
            {
                const std::string id(MenuItems[letter].id);
                menu->m_icons[letter] = document.GetElementById(id + "-icon");
                menu->m_glows[letter] = document.GetElementById(id + "-glow");
            }
        }
        return menu;
    }

    void LettersMenu::ShowLetter(std::string_view text, glm::vec2 from)
    {
        WriteSheet(text, from);
        m_isFromJournal = false;
        m_timeShown = 0.0f;
        m_isClosed = false;
        Show(MenuPage::Letter, TextDelay);
        m_selected = FindFirstSelected(MenuPage::Letter);
        m_isSelectedByMouse = false;
        Update(0.0f);
    }

    void LettersMenu::WriteSheet(std::string_view text, glm::vec2 from)
    {
        if (m_text != nullptr)
            m_text->SetInnerRML(FormatLetterText(text));
        m_from = from;
        m_sheetTime = 0.0f;
        QueueSound(MenuSound::Paper);
    }

    void LettersMenu::ShowJournal(Journal journal)
    {
        m_journal = std::move(journal);
        if (m_document != nullptr)
        {
            for (std::size_t row = 0; row < m_rows.size(); ++row)
                WriteName(m_document->GetElementById(std::format("episode-{}-name", row + 1)), m_journal[row].name);
            for (int letter = 0; letter < JournalLetterCount; ++letter)
            {
                const JournalLetter& entry = GetJournalLetter(m_journal, letter);
                WriteName(m_document->GetElementById(std::string(GetItem(letter).id) + "-name"), entry.levelName);
                if (Rml::Element* element = GetItemElement(letter))
                    element->SetClass("found", entry.isFound);
            }
        }

        m_timeShown = 0.0f;
        m_isClosed = false;
        Show(MenuPage::Letters, JournalDelay, JournalStagger);
        m_selected = FindFirstSelected(MenuPage::Letters);
        m_isSelectedByMouse = false;
        QueueSound(MenuSound::Paper);
        Update(0.0f);
    }

    bool LettersMenu::IsJournalShown() const noexcept
    {
        return IsShown() && m_motion.GetPage() == MenuPage::Letters;
    }

    void LettersMenu::Close()
    {
        Hide();
        m_isClosed = false;
    }

    void LettersMenu::Update(float deltaTime)
    {
        if (!IsShown())
            return;
        m_timeShown += deltaTime;
        if (m_motion.GetPage() == MenuPage::Letter)
            m_sheetTime += deltaTime;
        UpdateItems(deltaTime);
    }

    void LettersMenu::GoBack()
    {
        // At any moment, also while the sheet still flies: the player may have opened it by mistake in a fight.
        if (!IsShown() || m_isClosed || m_motion.GetNextPage().has_value())
            return;
        QueueSound(MenuSound::Back);
        if (m_motion.GetPage() == MenuPage::Letter && m_isFromJournal)
            m_motion.GoTo(MenuPage::Letters);
        else
            m_isClosed = true;
    }

    void LettersMenu::Resume()
    {
        if (!IsShown() || m_isClosed)
            return;
        QueueSound(MenuSound::Back);
        m_isClosed = true;
    }

    void LettersMenu::PressSelected()
    {
        if (m_motion.GetPage() == MenuPage::Letter)
            GoBack();
        else
            MenuScreen::PressSelected();
    }

    std::optional<int> LettersMenu::GetSelectedLetter() const
    {
        return m_selected.has_value() && *m_selected < JournalLetterCount ? m_selected : std::nullopt;
    }

    void LettersMenu::SelectInJournal(std::optional<int> letter)
    {
        Select(letter.has_value() ? *letter : FindItem("letters-back"), false);
    }

    void LettersMenu::MoveSelection(int step)
    {
        if (IsJournalShown() && m_motion.CanPress())
            SelectInJournal(StepDownJournal(m_journal, GetSelectedLetter(), step));
    }

    void LettersMenu::ChangeSelected(int step)
    {
        // Nothing selected (the mouse has left a letter): left and right have nowhere to go from.
        if (IsJournalShown() && m_motion.CanPress() && m_selected.has_value())
            SelectInJournal(StepAcrossJournal(m_journal, GetSelectedLetter(), step));
    }

    float LettersMenu::GetDarkening() const noexcept
    {
        return IsShown() ? Ease(m_timeShown, DarkeningDuration) : 0.0f;
    }

    bool LettersMenu::TakeClosing()
    {
        return std::exchange(m_isClosed, false);
    }

    void LettersMenu::Act(int itemIndex)
    {
        // The sound of the press was played with it.
        if (itemIndex < JournalLetterCount)
        {
            m_lastRead = itemIndex;
            m_isFromJournal = true;
            const Rml::Element* icon = m_icons[static_cast<std::size_t>(itemIndex)];
            WriteSheet(GetJournalLetter(m_journal, itemIndex).text,
                       icon != nullptr ? FindMiddle(*m_icons[static_cast<std::size_t>(itemIndex)]) : glm::vec2(0.0f));
            m_motion.GoTo(MenuPage::Letter);
        }
        else if (m_motion.GetPage() == MenuPage::Letter && m_isFromJournal)
            m_motion.GoTo(MenuPage::Letters);
        else
            m_isClosed = true;
    }

    bool LettersMenu::IsItemAvailable(int itemIndex) const
    {
        return itemIndex >= JournalLetterCount || GetJournalLetter(m_journal, itemIndex).isFound;
    }

    bool LettersMenu::HasFog(int itemIndex) const
    {
        return itemIndex >= JournalLetterCount;
    }

    Rml::Element* LettersMenu::FindGrowingPart(int itemIndex, float hover, float reveal, float deltaTime)
    {
        if (itemIndex >= JournalLetterCount)
            return MenuScreen::FindGrowingPart(itemIndex, hover, reveal, deltaTime);
        SetOpacity(m_glows[static_cast<std::size_t>(itemIndex)], hover);
        return m_icons[static_cast<std::size_t>(itemIndex)];
    }

    std::optional<int> LettersMenu::FindFirstSelected(MenuPage page) const
    {
        // The only item of the page of a letter, lit from the beginning, as on the Credits.
        if (page == MenuPage::Letter)
            return FindItem("letter-back");
        // The letter read last (the player comes back from it), or the first one found; BACK if there is none.
        if (m_lastRead.has_value() && GetJournalLetter(m_journal, *m_lastRead).isFound)
            return m_lastRead;
        const std::optional<int> first = StepDownJournal(m_journal, std::nullopt, 1);
        return first.has_value() ? first : FindItem("letters-back");
    }

    void LettersMenu::UpdatePage(float /*deltaTime*/)
    {
        if (m_motion.GetPage() == MenuPage::Letters)
        {
            const float reveal = m_motion.GetReveal(0);
            SetOpacity(m_title, reveal);
            for (Rml::Element* row : m_rows)
                SetOpacity(row, reveal);
        }
        else
            UpdateSheet();
    }

    void LettersMenu::UpdateSheet()
    {
        if (m_sheet == nullptr)
            return;

        // Fast at first, slower and slower towards its place (the cube of what is left of the way).
        const float left = 1.0f - std::min(m_sheetTime / FlightDuration, 1.0f);
        const float way = 1.0f - left * left * left;

        // From the place it was opened from to its own: how far its middle still is from there. The layout of the sheet does
        // not know of its transform, so its place is always that of its end.
        const glm::vec2 offset = (m_from - FindMiddle(*m_sheet)) * (1.0f - way);
        SetProperty(m_sheet, "transform",
                    std::format("translate({:.1f}px, {:.1f}px) scale({:.3f}) rotate({:.2f}deg)", offset.x, offset.y,
                                glm::mix(FlightStartScale, 1.0f, way), FlightStartAngle * (1.0f - way)));
        // Going back to the journal it fades out with BACK.
        const float leaving = m_motion.GetNextPage().has_value() ? m_motion.GetReveal(0) : 1.0f;
        SetOpacity(m_sheet, Ease(m_sheetTime, SheetFadeDuration) * leaving);
        SetOpacity(m_text, Ease(m_sheetTime - TextDelay, TextFadeDuration));
    }
}
