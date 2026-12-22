#include "Application/MenuAmbience.h"

#include <glm/trigonometric.hpp>

#include <cmath>

namespace Abomination
{
    MenuAmbience::MenuAmbience(std::uint32_t seed)
        : m_random(seed)
    {
        Restart();
    }

    void MenuAmbience::Restart()
    {
        m_timeLeft = m_random.GetFloat(ShortestPause, LongestPause);
    }

    std::optional<MenuAmbience::Call> MenuAmbience::Update(float deltaTime)
    {
        m_timeLeft -= deltaTime;
        if (m_timeLeft > 0.0f)
            return std::nullopt;
        Restart();

        // Left or right of the ears, at random: -1 or 1.
        const float side = m_random.GetIndex(2) == 0 ? -1.0f : 1.0f;
        Call call;
        if (m_random.GetIndex(2) == 0)
        {
            // A fly by one ear, about at its height, a little ahead or behind.
            call.kind = Kind::Fly;
            call.offset = {side * m_random.GetFloat(FlyNearest, FlyFarthest), m_random.GetFloat(0.0f, 0.5f),
                           m_random.GetFloat(-1.0f, 2.0f)};
            call.pitch = m_random.GetFloat(0.9f, 1.15f);
            call.volume = m_random.GetFloat(0.6f, 1.0f);
        }
        else
        {
            // A crow far away, between 20 and 80 degrees to one side of straight ahead (never right behind: the ear can
            // hardly tell behind from ahead), up in the trees.
            call.kind = Kind::Crow;
            const float distance = m_random.GetFloat(CrowNearest, CrowFarthest);
            const float angle = glm::radians(m_random.GetFloat(20.0f, 80.0f));
            call.offset = {side * distance * std::sin(angle), m_random.GetFloat(4.0f, 8.0f), distance * std::cos(angle)};
            call.pitch = m_random.GetFloat(0.9f, 1.05f);
            call.volume = m_random.GetFloat(0.7f, 1.0f);
        }
        return call;
    }
}
