#pragma once

#include "Core/Time/Clock.h"

#include <string>
#include <string_view>

namespace Abomination::Core
{
    // How long each step of a long job took, for the log: "level mesh 1340 ms, water 388 ms". A job that is slow (the
    // start of the game, the loading of a level) says where its time goes.
    class StepTimes
    {
    public:
        // The first step starts now.
        StepTimes();

        // The step that ran since the last one finished (or since the start) is done: its time goes into the text under
        // this name.
        void Finish(std::string_view name);

        // Adds a remark after the last step: "(textures 67 ms of it)".
        void AddNote(std::string_view note);

        // The steps so far, and the time since the start (milliseconds).
        [[nodiscard]] const std::string& GetText() const { return m_text; }
        [[nodiscard]] double GetTotalMilliseconds() const;

    private:
        TimePoint m_start;
        TimePoint m_stepStart;
        std::string m_text;
    };
}
