#include "Core/Time/StepTimes.h"

#include <format>

namespace Abomination::Core
{
    StepTimes::StepTimes()
        : m_start(Clock::now())
        , m_stepStart(m_start)
    {}

    void StepTimes::Finish(std::string_view name)
    {
        const TimePoint now = Clock::now();
        m_text += std::format("{}{} {:.0f} ms", m_text.empty() ? "" : ", ", name,
                              std::chrono::duration<double, std::milli>(now - m_stepStart).count());
        m_stepStart = now;
    }

    void StepTimes::AddNote(std::string_view note)
    {
        m_text += std::format(" ({})", note);
    }

    double StepTimes::GetTotalMilliseconds() const
    {
        return std::chrono::duration<double, std::milli>(Clock::now() - m_start).count();
    }
}
