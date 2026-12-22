#include "UI/GameOptions.h"

#include "Core/Files/SettingsFile.h"

#include <gtest/gtest.h>

namespace Abomination::UI
{
    TEST(GameOptions, TheMiddleStepsChangeNothing)
    {
        EXPECT_FLOAT_EQ(GetBrightnessStops(5), 0.0f);
    }

    TEST(GameOptions, TheEndsOfTheBars)
    {
        EXPECT_FLOAT_EQ(GetBrightnessStops(0), -1.0f);
        EXPECT_FLOAT_EQ(GetBrightnessStops(10), 1.0f);
        EXPECT_FLOAT_EQ(GetBrightnessStops(99), 1.0f);
    }

    TEST(GameOptions, AreWrittenAndReadBack)
    {
        GameOptions written;
        written.display.windowMode = Platform::ScreenMode::Fullscreen;
        written.display.resolution = {1600, 900};
        written.display.vSync = Platform::VSyncMode::Adaptive;
        written.display.fpsLimit = 144;
        written.display.isFPSShown = true;
        written.display.brightness = 7;
        Core::SettingsFile writer;
        BindGameOptions(writer, written);
        const std::string text = writer.Write();

        GameOptions read;
        Core::SettingsFile reader;
        BindGameOptions(reader, read);
        ASSERT_TRUE(reader.Read(text).has_value());

        EXPECT_EQ(read.display.windowMode, Platform::ScreenMode::Fullscreen);
        EXPECT_EQ(read.display.resolution, (Platform::WindowSize{1600, 900}));
        EXPECT_EQ(read.display.vSync, Platform::VSyncMode::Adaptive);
        EXPECT_EQ(read.display.fpsLimit, 144);
        EXPECT_TRUE(read.display.isFPSShown);
        EXPECT_EQ(read.display.brightness, 7);
    }

    TEST(GameOptions, TheOldSwitchOfFXAAIsReadAndNotWrittenAgain)
    {
        GameOptions options;
        Core::SettingsFile file;
        BindGameOptions(file, options);
        ASSERT_TRUE(file.Read("graphics.fxaa = false\ngraphics.bloom = false\n").has_value());
        EXPECT_EQ(options.graphics.antiAliasing, GraphicsAntiAliasing::Off);
        EXPECT_FALSE(options.graphics.isBloomEnabled);

        const std::string text = file.Write();
        EXPECT_EQ(text.find("graphics.fxaa"), std::string::npos);
        EXPECT_NE(text.find("graphics.anti_aliasing = off"), std::string::npos);
    }

    TEST(GameOptions, TheOldColorGradingIsReadPastAndNotWrittenAgain)
    {
        // The lines after it are still read: a file of 0.5 keeps its film grain and its volume.
        GameOptions options;
        Core::SettingsFile file;
        BindGameOptions(file, options);
        ASSERT_TRUE(file.Read("graphics.color_grading = false\ngraphics.film_grain = false\naudio.master = 3\n").has_value());
        EXPECT_FALSE(options.graphics.isFilmGrainEnabled);
        EXPECT_EQ(options.audio.master, 3);
        EXPECT_FALSE(file.Read("graphics.color_grading = maybe\n").has_value());

        EXPECT_EQ(file.Write().find("color_grading"), std::string::npos);
    }

    TEST(GameOptions, TheOldCloudsAreReadPastAndNotWrittenAgain)
    {
        GameOptions options;
        Core::SettingsFile file;
        BindGameOptions(file, options);
        ASSERT_TRUE(file.Read("graphics.clouds = high\ngraphics.light_shafts = false\n").has_value());
        EXPECT_FALSE(options.graphics.areLightShaftsEnabled);
        EXPECT_FALSE(file.Read("graphics.clouds = maybe\n").has_value());

        EXPECT_EQ(file.Write().find("graphics.clouds"), std::string::npos);
    }
}
