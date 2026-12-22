#include "UI/OptionPictures.h"

#include "Application/HintPictures.h"

#include <gtest/gtest.h>

#include <format>

namespace Abomination::UI
{
    TEST(OptionPictures, TheValueChosenIsShown)
    {
        GameOptions options;
        options.graphics.isChromaticAberrationEnabled = true;
        const std::optional<OptionPicture> on = FindOptionPicture("CHROMATIC ABERRATION", options);
        ASSERT_TRUE(on.has_value());
        EXPECT_EQ(on->image, "Images/Hints/ChromaticAberrationOn.jpg");
        EXPECT_EQ(on->values[on->chosen], "ON");

        options.graphics.isChromaticAberrationEnabled = false;
        const std::optional<OptionPicture> off = FindOptionPicture("CHROMATIC ABERRATION", options);
        ASSERT_TRUE(off.has_value());
        EXPECT_EQ(off->image, "Images/Hints/ChromaticAberrationOff.jpg");
        EXPECT_EQ(off->values[off->chosen], "OFF");
    }

    TEST(OptionPictures, ARowSeenAtOnceBehindTheMenuHasNone)
    {
        for (const std::string_view row : {"FIELD OF VIEW", "VIGNETTE", "FILM GRAIN", "BRIGHTNESS", "MASTER VOLUME", ""})
            EXPECT_FALSE(FindOptionPicture(row, GameOptions()).has_value()) << row;
    }
}
