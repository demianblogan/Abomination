#include "Core/Time/StepTimes.h"

#include <gtest/gtest.h>

namespace Abomination::Core
{
    TEST(StepTimes, NamesEveryStepInOrderWithANote)
    {
        StepTimes steps;
        steps.Finish("map");
        steps.AddNote("textures 0 ms of it");
        steps.Finish("audio");

        // "map 0 ms (textures 0 ms of it), audio 0 ms": the times are whatever the machine took.
        const std::string& text = steps.GetText();
        const std::size_t map = text.find("map ");
        const std::size_t note = text.find(" (textures 0 ms of it), ");
        const std::size_t audio = text.find("audio ");
        ASSERT_NE(map, std::string::npos);
        ASSERT_NE(note, std::string::npos);
        ASSERT_NE(audio, std::string::npos);
        EXPECT_LT(map, note);
        EXPECT_LT(note, audio);
        EXPECT_EQ(text.substr(text.size() - 3), " ms");
    }

    TEST(StepTimes, NothingFinishedIsAnEmptyText)
    {
        const StepTimes steps;
        EXPECT_TRUE(steps.GetText().empty());
        EXPECT_GE(steps.GetTotalMilliseconds(), 0.0);
    }
}
