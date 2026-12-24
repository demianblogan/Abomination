#include "UI/MenuMotion.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace Abomination::UI
{
    void MenuMotion::Start(MenuPage firstPage, float firstDelay, float stagger)
    {
        *this = MenuMotion();
        m_page = firstPage;
        m_pageDelay = firstDelay;
        m_stagger = stagger;
    }

    void MenuMotion::Update(float deltaTime)
    {
        m_pageTime += deltaTime;

        if (m_pressedItem.has_value())
        {
            m_pressTime += deltaTime;
            if (m_pressTime >= PressDuration)
            {
                m_finishedItem = std::exchange(m_pressedItem, std::nullopt);
                m_pressTime = 0.0f;
            }
        }

        // The old page has faded out: the new one appears from now, at once (no wait as for the first page).
        if (m_nextPage.has_value())
        {
            m_leaveTime += deltaTime;
            if (m_leaveTime >= LeaveDuration)
            {
                m_page = *std::exchange(m_nextPage, std::nullopt);
                m_leaveTime = 0.0f;
                m_pageTime = 0.0f;
                m_pageDelay = 0.0f;
            }
        }
    }

    std::optional<MenuPage> MenuMotion::GetNextPage() const noexcept
    {
        return m_nextPage;
    }

    MenuPage MenuMotion::GetPage() const noexcept
    {
        return m_page;
    }

    float MenuMotion::GetReveal(int item) const noexcept
    {
        // Item n begins n staggers after the first, and appears over RevealDuration.
        const float start = m_pageDelay + static_cast<float>(item) * m_stagger;
        const float reveal = std::clamp((m_pageTime - start) / RevealDuration, 0.0f, 1.0f);
        const float left = m_nextPage.has_value() ? 1.0f - std::min(m_leaveTime / LeaveDuration, 1.0f) : 1.0f;
        return reveal * left;
    }

    bool MenuMotion::CanPress() const noexcept
    {
        return !m_pressedItem.has_value() && !m_finishedItem.has_value() && !m_nextPage.has_value();
    }

    void MenuMotion::Press(int item)
    {
        if (!CanPress())
            return;
        m_pressedItem = item;
        m_pressTime = 0.0f;
    }

    float MenuMotion::GetPulse(int item) const noexcept
    {
        if (m_pressedItem != item)
            return 0.0f;
        // Half a sine wave over the press: up and down once, smoothly.
        return std::sin(std::numbers::pi_v<float> * std::min(m_pressTime / PressDuration, 1.0f));
    }

    std::optional<int> MenuMotion::TakePressed()
    {
        return std::exchange(m_finishedItem, std::nullopt);
    }

    void MenuMotion::GoTo(MenuPage page)
    {
        if (m_nextPage.has_value() || page == m_page)
            return;
        m_nextPage = page;
        m_leaveTime = 0.0f;
    }
}
