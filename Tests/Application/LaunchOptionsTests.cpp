#include "Application/LaunchOptions.h"

#include <gtest/gtest.h>

#include <array>
#include <string_view>

namespace Abomination
{
    TEST(LaunchOptions, NoArgumentsStartTheGameNormally)
    {
        const LaunchOptions options = ParseLaunchOptions({});

        EXPECT_FALSE(options.isBenchmark);
        EXPECT_FALSE(options.isBake);
        EXPECT_FALSE(options.isFlashlightOn);
        EXPECT_FALSE(options.isSweep);
        EXPECT_TRUE(options.unknownArguments.empty());
        EXPECT_FALSE(StartsInLevel(options));
    }

    TEST(LaunchOptions, MeasuringGoesStraightIntoTheLevel)
    {
        for (const std::string_view argument : {"--benchmark", "--route", "--sweep", "--bake", "--start=0,0,0,90",
                                                   "--map=Maps/Test.map"})
        {
            const std::array<std::string_view, 1> arguments{argument};

            EXPECT_TRUE(StartsInLevel(ParseLaunchOptions(arguments))) << argument;
        }
    }

    TEST(LaunchOptions, ScreenshotOpensTheMenu)
    {
        const std::array<std::string_view, 1> arguments{"--screenshot"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isScreenshot);
        EXPECT_FALSE(StartsInLevel(options));
    }

    TEST(LaunchOptions, RecordTakesWholeSeconds)
    {
        const auto parse = [](std::string_view argument)
        {
            return ParseLaunchOptions(std::array<std::string_view, 1>{argument});
        };

        EXPECT_EQ(parse("--record=8").recordedSeconds, 8);
        EXPECT_EQ(parse("--record=100000").recordedSeconds, LongestRecording);
        EXPECT_FALSE(StartsInLevel(parse("--record=8")));
        for (const std::string_view wrong : {"--record=", "--record=long", "--record=0", "--record=5s"})
        {
            EXPECT_EQ(parse(wrong).recordedSeconds, 0) << wrong;
            EXPECT_EQ(parse(wrong).unknownArguments.size(), 1u) << wrong;
        }
    }

    TEST(LaunchOptions, DogsTakesANumber)
    {
        const auto parse = [](std::string_view argument)
        {
            return ParseLaunchOptions(std::array<std::string_view, 1>{argument});
        };

        EXPECT_EQ(parse("--dogs=5").packSize, 5);
        EXPECT_EQ(parse("--dogs=1000").packSize, LargestPack);
        EXPECT_TRUE(StartsInLevel(parse("--dogs=5")));
        EXPECT_EQ(parse("--dogs=many").packSize, 0);
        EXPECT_EQ(parse("--dogs=many").unknownArguments.size(), 1u);
    }

    TEST(LaunchOptions, MapIsRecognized)
    {
        const std::array<std::string_view, 2> arguments{"--bake", "--map=Maps/MainMenu.map"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isBake);
        EXPECT_EQ(options.mapPath, "Maps/MainMenu.map");
        EXPECT_TRUE(options.unknownArguments.empty());
    }

    TEST(LaunchOptions, BenchmarkIsRecognized)
    {
        const std::array<std::string_view, 1> arguments{"--benchmark"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isBenchmark);
        EXPECT_TRUE(options.unknownArguments.empty());
    }

    TEST(LaunchOptions, RouteIsRecognized)
    {
        const std::array<std::string_view, 1> arguments{"--route"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isRoute);
        EXPECT_FALSE(options.isBenchmark);
        EXPECT_TRUE(options.unknownArguments.empty());
    }

    TEST(LaunchOptions, BakeIsRecognized)
    {
        const std::array<std::string_view, 1> arguments{"--bake"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isBake);
        EXPECT_FALSE(options.isBenchmark);
        EXPECT_TRUE(options.unknownArguments.empty());
    }

    TEST(LaunchOptions, DraftBakeIsRecognized)
    {
        const std::array<std::string_view, 1> arguments{"--bake=draft"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isBake);
        EXPECT_TRUE(options.isBakeDraft);
        EXPECT_TRUE(options.unknownArguments.empty());
    }

    TEST(LaunchOptions, SweepIsRecognized)
    {
        const std::array<std::string_view, 1> arguments{"--sweep"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isSweep);
        EXPECT_FALSE(options.isBenchmark);
        EXPECT_TRUE(options.unknownArguments.empty());
    }

    TEST(LaunchOptions, HintPicturesTakeTheKeysOfTheirScenes)
    {
        const std::array<std::string_view, 1> all = {"--hint-pictures"};
        EXPECT_TRUE(ParseLaunchOptions(all).isHintPictures);
        EXPECT_TRUE(ParseLaunchOptions(all).hintScenes.empty());

        const std::array<std::string_view, 1> some = {"--hint-pictures=bloom,,light-shafts"};
        const LaunchOptions options = ParseLaunchOptions(some);
        EXPECT_TRUE(options.isHintPictures);
        EXPECT_EQ(options.hintScenes, (std::vector<std::string>{"bloom", "light-shafts"}));
        EXPECT_TRUE(StartsInLevel(options));
        EXPECT_TRUE(options.unknownArguments.empty());
    }

    TEST(LaunchOptions, SweepTakesTheKeysOfItsSteps)
    {
        const std::array<std::string_view, 1> arguments{"--sweep=ao,,aoread,"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isSweep);
        ASSERT_EQ(options.sweepSteps.size(), 2u);
        EXPECT_EQ(options.sweepSteps[0], "ao");
        EXPECT_EQ(options.sweepSteps[1], "aoread");
        EXPECT_TRUE(options.unknownArguments.empty());
    }

    TEST(LaunchOptions, FlashlightIsRecognized)
    {
        const std::array<std::string_view, 2> arguments{"--benchmark", "--flashlight"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isFlashlightOn);
        EXPECT_TRUE(options.isBenchmark);
        EXPECT_TRUE(options.unknownArguments.empty());
    }

    TEST(LaunchOptions, StartPlaceIsFourNumbers)
    {
        const std::array<std::string_view, 1> arguments{"--start=384,-1280.5,-24,90"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        ASSERT_TRUE(options.startPlace.has_value());
        EXPECT_DOUBLE_EQ((*options.startPlace)[0], 384.0);
        EXPECT_DOUBLE_EQ((*options.startPlace)[1], -1280.5);
        EXPECT_DOUBLE_EQ((*options.startPlace)[2], -24.0);
        EXPECT_DOUBLE_EQ((*options.startPlace)[3], 90.0);
        EXPECT_DOUBLE_EQ((*options.startPlace)[4], 0.0);
    }

    TEST(LaunchOptions, StartPlaceMayHaveAPitch)
    {
        const std::array<std::string_view, 1> arguments{"--start=1,2,3,315,-12.5"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        ASSERT_TRUE(options.startPlace.has_value());
        EXPECT_DOUBLE_EQ((*options.startPlace)[3], 315.0);
        EXPECT_DOUBLE_EQ((*options.startPlace)[4], -12.5);
    }

    TEST(LaunchOptions, StartPlaceThatIsNotFourOrFiveNumbersIsUnknown)
    {
        const std::array<std::string_view, 4> arguments{"--start=1,2,3", "--start=1,2,3,4,5,6", "--start=a,2,3,4",
                                                        "--start=1,2,3,4,"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_FALSE(options.startPlace.has_value());
        EXPECT_EQ(options.unknownArguments.size(), 4u);
    }

    TEST(LaunchOptions, UnknownArgumentsAreKeptForTheLog)
    {
        const std::array<std::string_view, 3> arguments{"--fast", "--benchmark", "level2"};

        const LaunchOptions options = ParseLaunchOptions(arguments);

        EXPECT_TRUE(options.isBenchmark);
        ASSERT_EQ(options.unknownArguments.size(), 2u);
        EXPECT_EQ(options.unknownArguments[0], "--fast");
        EXPECT_EQ(options.unknownArguments[1], "level2");
    }
}
