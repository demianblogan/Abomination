#include "Audio/SoundTuning.h"

#include <gtest/gtest.h>

namespace Abomination::Audio
{
    TEST(SoundTuning, ReadsAVolumeForEveryName)
    {
        const auto tuning = ParseSoundTuning("# The sounds\r\n"
                                             "\r\n"
                                             "Sounds/Weapons/Shotgun/Fire = 0.45\r\n"
                                             "Music/MainMenuTheme.mp3=1.2\n");

        ASSERT_TRUE(tuning.has_value());
        EXPECT_EQ(tuning->size(), 2u);
        EXPECT_FLOAT_EQ(FindTunedVolume(*tuning, "Sounds/Weapons/Shotgun/Fire"), 0.45f);
        EXPECT_FLOAT_EQ(FindTunedVolume(*tuning, "Music/MainMenuTheme.mp3"), 1.2f);
    }

    TEST(SoundTuning, ASoundNotTunedPlaysAsTheCodeSays)
    {
        EXPECT_FLOAT_EQ(FindTunedVolume(SoundTuning{}, "Sounds/Player/Jump"), 1.0f);
    }

    TEST(SoundTuning, TellsTheFirstLineItCannotRead)
    {
        EXPECT_EQ(ParseSoundTuning("A = 1\r\nB 0.5\r\n").error(), "line 2: not \"name = volume\"");
        EXPECT_EQ(ParseSoundTuning("A = loud\r\n").error(), "line 1: no volume after the name");
        EXPECT_EQ(ParseSoundTuning("A = -1\r\n").error(), "line 1: no volume after the name");
        EXPECT_EQ(ParseSoundTuning("A =\r\n").error(), "line 1: no volume after the name");
    }

    TEST(SoundTuning, WritesTheNamesInOrderUnderTheOldComment)
    {
        const SoundTuning tuning = {{"Sounds/UI/MenuItemPress", 1.0f}, {"Music/MainMenuTheme.mp3", 0.8f}};

        const std::string text = FormatSoundTuning(tuning, "# What the file is\r\n# Second line\r\nOld = 2.00\r\n");

        EXPECT_EQ(text, "# What the file is\r\n# Second line\r\n"
                        "Music/MainMenuTheme.mp3 = 0.80\r\n"
                        "Sounds/UI/MenuItemPress = 1.00\r\n");
    }

    TEST(SoundTuning, WhatIsWrittenIsReadBack)
    {
        const SoundTuning tuning = {{"Sounds/Enemies/Dog/Bark", 1.35f}, {"Sounds/Ambient/WindLoop.ogg", 0.5f}};

        const auto read = ParseSoundTuning(FormatSoundTuning(tuning, ""));

        ASSERT_TRUE(read.has_value());
        EXPECT_EQ(*read, tuning);
    }
}
