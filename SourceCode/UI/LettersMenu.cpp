#include "UI/LettersMenu.h"

#include "UI/LetterText.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>
#include <glm/common.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // The items of the document (see MenuScreen) and its pages.
        constexpr MenuItemInfo MenuItems[] = {
            {"letter-back", MenuPage::Letter},
        };
        constexpr std::pair<MenuPage, std::string_view> Pages[] = {
            {MenuPage::Letter, "letter-page"},
        };

        // The dark behind the letter, as fast as behind the pause menu.
        constexpr float DarkeningDuration = 0.2f;

        // The sheet flies in over this time, from this share of its size and this much turned (degrees); it is seen from
        // the first part of the flight on. Then the text: it begins TextDelay after the sheet does. BACK with it.
        constexpr float FlightDuration = 0.4f;
        constexpr float FlightStartScale = 0.12f;
        constexpr float FlightStartAngle = -6.0f;
        constexpr float SheetFadeDuration = 0.1f;
        constexpr float TextDelay = 0.3f;
        constexpr float TextFadeDuration = 0.3f;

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
        }
        return menu;
    }

    void LettersMenu::ShowLetter(std::string_view text, glm::vec2 from)
    {
        if (m_text != nullptr)
            m_text->SetInnerRML(FormatLetterText(text));
        m_from = from;
        m_timeShown = 0.0f;
        m_isClosed = false;
        Show(MenuPage::Letter, TextDelay);
        // BACK is lit from the beginning, as on the Credits: the only item of the page.
        m_selected = FindItem("letter-back");
        m_isSelectedByMouse = false;
        QueueSound(MenuSound::Paper);
        Update(0.0f);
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
        UpdateItems(deltaTime);
    }

    void LettersMenu::GoBack()
    {
        // At any moment, also while the sheet still flies: the player may have opened it by mistake in a fight.
        if (!IsShown() || m_isClosed)
            return;
        QueueSound(MenuSound::Back);
        m_isClosed = true;
    }

    void LettersMenu::PressSelected()
    {
        GoBack();
    }

    float LettersMenu::GetDarkening() const noexcept
    {
        return IsShown() ? Ease(m_timeShown, DarkeningDuration) : 0.0f;
    }

    bool LettersMenu::TakeClosing()
    {
        return std::exchange(m_isClosed, false);
    }

    void LettersMenu::Act(int /*itemIndex*/)
    {
        // BACK clicked, the only item: its sound was played with the click.
        m_isClosed = true;
    }

    void LettersMenu::UpdatePage(float /*deltaTime*/)
    {
        if (m_sheet == nullptr)
            return;

        // Fast at first, slower and slower towards its place (the cube of what is left of the way).
        const float left = 1.0f - std::min(m_timeShown / FlightDuration, 1.0f);
        const float way = 1.0f - left * left * left;

        // From the place it was opened from to its own: how far its middle still is from there. The layout of the sheet does
        // not know of its transform, so its place is always that of its end.
        const Rml::Vector2f corner = m_sheet->GetAbsoluteOffset(Rml::BoxArea::Border);
        const Rml::Vector2f size = m_sheet->GetBox().GetSize(Rml::BoxArea::Border);
        const glm::vec2 middle(corner.x + size.x * 0.5f, corner.y + size.y * 0.5f);
        const glm::vec2 offset = (m_from - middle) * (1.0f - way);
        SetProperty(m_sheet, "transform",
                    std::format("translate({:.1f}px, {:.1f}px) scale({:.3f}) rotate({:.2f}deg)", offset.x, offset.y,
                                glm::mix(FlightStartScale, 1.0f, way), FlightStartAngle * (1.0f - way)));
        SetOpacity(m_sheet, Ease(m_timeShown, SheetFadeDuration));
        SetOpacity(m_text, Ease(m_timeShown - TextDelay, TextFadeDuration));
    }
}
