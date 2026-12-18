#include "Application/ScreenFlow.h"

#include <algorithm>
#include <utility>

namespace Abomination
{
    ScreenFlow::ScreenFlow(GameScreen firstScreen, bool isFadingIn)
        : m_screen(firstScreen)
        , m_begunScreen(firstScreen)
        , m_phase(isFadingIn ? Phase::FadingIn : Phase::Shown)
    {}

    void ScreenFlow::Update(float deltaTime)
    {
        switch (m_phase)
        {
        case Phase::FadingIn:
            m_progress += deltaTime / ScreenFadeInDuration;
            if (m_progress >= 1.0f)
            {
                m_phase = Phase::Shown;
                m_progress = 0.0f;
                m_timeShown = 0.0f;
            }
            break;

        case Phase::Shown:
            m_timeShown += deltaTime;
            break;

        case Phase::FadingOut:
            m_progress += deltaTime / ScreenFadeOutDuration;
            if (m_progress >= 1.0f)
            {
                // Full black: the next screen begins and comes out of the dark. The frame it begins in may be a long one
                // (a level loading), so the fade in starts only in the next Update, from black.
                m_screen = *std::exchange(m_nextScreen, std::nullopt);
                m_begunScreen = m_screen;
                m_phase = Phase::FadingIn;
                m_progress = 0.0f;
            }
            break;
        }
    }

    bool ScreenFlow::GoTo(GameScreen nextScreen)
    {
        if (m_phase == Phase::FadingOut)
            return false;

        // A fade in cut short (a click while the menu still comes out of the dark) goes back from the darkness it has
        // reached, not from full black: the picture does not jump.
        m_progress = m_phase == Phase::FadingIn ? 1.0f - m_progress : 0.0f;
        m_phase = Phase::FadingOut;
        m_nextScreen = nextScreen;
        return true;
    }

    std::optional<GameScreen> ScreenFlow::TakeBegunScreen()
    {
        return std::exchange(m_begunScreen, std::nullopt);
    }

    GameScreen ScreenFlow::GetScreen() const noexcept
    {
        return m_screen;
    }

    float ScreenFlow::GetDarkness() const noexcept
    {
        float linear = 0.0f;
        switch (m_phase)
        {
        case Phase::FadingIn:
            linear = 1.0f - m_progress;
            break;
        case Phase::Shown:
            linear = 0.0f;
            break;
        case Phase::FadingOut:
            linear = m_progress;
            break;
        }

        // Smoothstep, 3t² - 2t³: starts and ends slowly, so the black neither snaps on nor off.
        const float t = std::clamp(linear, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    float ScreenFlow::GetTimeShown() const noexcept
    {
        return m_phase == Phase::Shown ? m_timeShown : 0.0f;
    }

    bool ScreenFlow::IsLeaving() const noexcept
    {
        return m_phase == Phase::FadingOut;
    }
}
