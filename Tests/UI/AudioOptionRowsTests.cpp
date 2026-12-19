#include "UI/AudioOptionRows.h"

#include "Core/Files/SettingsFile.h"

#include <gtest/gtest.h>

namespace Abomination::UI
{
    namespace
    {
        constexpr int MasterRow = 0;
        constexpr int MonstersRow = 3;
    }

    TEST(AudioOptionRows, AreSlidersFullByDefault)
    {
        const AudioOptions options;
        for (int row = 0; row < AudioRowCount; ++row)
        {
            const OptionRowView view = DescribeAudioRow(row, options);
            EXPECT_TRUE(view.isBar);
            EXPECT_EQ(view.filledSteps, OptionStepCount);
            EXPECT_EQ(view.text, "100%");
            EXPECT_FALSE(view.canIncrease);
        }
        EXPECT_EQ(GetAudioRowHint(MonstersRow).title, "MONSTERS");
    }

    TEST(AudioOptionRows, StopAtTheEnds)
    {
        AudioOptions options;
        EXPECT_FALSE(ChangeAudioRow(MasterRow, 1, options));
        EXPECT_TRUE(ChangeAudioRow(MasterRow, -1, options));
        EXPECT_EQ(options.master, OptionStepCount - 1);
        EXPECT_TRUE(SetAudioRowSteps(MonstersRow, 0, options));
        EXPECT_EQ(options.monsters, 0);
        EXPECT_FALSE(ChangeAudioRow(MonstersRow, -1, options));
    }

    TEST(AudioOptionRows, TheVolumeFallsAsTheSquareOfTheSteps)
    {
        EXPECT_FLOAT_EQ(GetVolume(OptionStepCount), 1.0f);
        EXPECT_FLOAT_EQ(GetVolume(OptionStepCount / 2), 0.25f);
        EXPECT_FLOAT_EQ(GetVolume(0), 0.0f);
    }

    TEST(AudioOptions, AreWrittenAndReadBack)
    {
        GameOptions written;
        written.audio.music = 3;
        written.audio.interfaceSounds = 7;
        Core::SettingsFile writer;
        BindGameOptions(writer, written);
        const std::string text = writer.Write();

        GameOptions read;
        Core::SettingsFile reader;
        BindGameOptions(reader, read);
        ASSERT_TRUE(reader.Read(text).has_value());
        EXPECT_EQ(read.audio, written.audio);
    }
}
