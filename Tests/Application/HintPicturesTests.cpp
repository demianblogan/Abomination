#include "Application/HintPictures.h"

#include <gtest/gtest.h>

#include <set>
#include <string>
#include <vector>

namespace Abomination
{
    // A frame whose pixels tell where they were: red is the column, green the row (from the bottom).
    Core::Image MakeFrame(int width, int height)
    {
        Core::Image frame{.width = width, .height = height};
        for (int row = 0; row < height; ++row)
            for (int column = 0; column < width; ++column)
                frame.pixels.insert(frame.pixels.end(),
                                    {static_cast<std::uint8_t>(column), static_cast<std::uint8_t>(row), 0, 255});
        return frame;
    }

    TEST(HintPictures, TheWholeScreenIsNotCut)
    {
        const Core::Image frame = MakeFrame(16, 9);
        EXPECT_EQ(CutHintPicture(frame, 1.0f, {0.5f, 0.5f}).pixels, frame.pixels);
    }

    TEST(HintPictures, APartIsCutAroundItsMiddleAndStaysInside)
    {
        const Core::Image frame = MakeFrame(160, 90);
        const Core::Image middle = CutHintPicture(frame, 0.5f, {0.5f, 0.5f});
        EXPECT_EQ(middle.width, 80);
        EXPECT_EQ(middle.height, 45);
        EXPECT_EQ(middle.pixels[0], 40);
        ASSERT_EQ(middle.pixels.size(), 80u * 45u * 4u);

        // Its middle at the top right corner of the screen: moved back until all of it is on the screen.
        const Core::Image corner = CutHintPicture(frame, 0.5f, {1.0f, 1.0f});
        EXPECT_EQ(corner.pixels[0], 80);
        EXPECT_EQ(corner.pixels[1], 45);
    }

    TEST(HintPictures, ATornPictureIsOlderAboveTheTear)
    {
        const Core::Image newer = MakeFrame(16, 100);
        Core::Image older = newer;
        for (std::size_t index = 2; index < older.pixels.size(); index += 4)
            older.pixels[index] = 200;
        const Core::Image torn = TearHintPicture(older, newer);
        ASSERT_EQ(torn.pixels.size(), newer.pixels.size());
        EXPECT_EQ(torn.pixels[2], 0);
        EXPECT_EQ(torn.pixels[torn.pixels.size() - 2], 200);
    }

    TEST(HintPictures, EveryPictureIsSavedOnceAndOnlyWhileTheGameStandsStill)
    {
        HintPictureRun run({});
        std::multiset<std::string> saved;
        int sceneStarts = 0;
        for (int frame = 0; frame < 1'000'000 && !run.IsDone(); ++frame)
        {
            const HintPictureRun::Command command = run.GetCommand();
            sceneStarts += command.isSceneStart ? 1 : 0;
            if (command.isSaveDue)
            {
                EXPECT_TRUE(command.isStopped);
                saved.emplace(run.GetPicture().file);
            }
            // The blow is over before the game stops: the scene stands still in its effects.
            EXPECT_FALSE((command.isBlowDue || command.isShotDue) && command.isStopped);
            run.Advance();
        }
        ASSERT_TRUE(run.IsDone());
        EXPECT_EQ(sceneStarts, static_cast<int>(GetHintScenes().size()));

        std::multiset<std::string> expected;
        for (const HintScene& scene : GetHintScenes())
            for (const HintPicture& picture : scene.pictures)
                expected.emplace(picture.file);
        EXPECT_EQ(saved, expected);
    }

    TEST(HintPictures, ATurnEndsWhereTheSceneLooksInEveryPicture)
    {
        const std::vector<std::string> keys = {"motion-blur"};
        HintPictureRun run(keys);
        float angle = 0.0f;
        int savedCount = 0;
        while (!run.IsDone())
        {
            const HintPictureRun::Command command = run.GetCommand();
            angle += command.turn;
            if (command.isSaveDue)
            {
                // Turning in the very frame that is saved, and back at the angle of the scene.
                EXPECT_FLOAT_EQ(command.turn, HintPictureRun::TurnDegrees);
                EXPECT_FLOAT_EQ(angle, 0.0f);
                ++savedCount;
            }
            run.Advance();
        }
        EXPECT_EQ(savedCount, 2);
    }

    TEST(HintPictures, NoTwoPostEffectsMixInAPicture)
    {
        for (const HintScene& scene : GetHintScenes())
            for (const HintPicture& picture : scene.pictures)
            {
                UI::GameOptions options = GetHintPictureOptions({});
                picture.choose(options);
                const UI::GraphicsOptions& graphics = options.graphics;
                const int effects = (graphics.isBloomEnabled ? 1 : 0) + (graphics.isMotionBlurEnabled ? 1 : 0) +
                                    (graphics.isVignetteEnabled ? 1 : 0) + (graphics.isChromaticAberrationEnabled ? 1 : 0) +
                                    (graphics.isFilmGrainEnabled ? 1 : 0);
                EXPECT_LE(effects, 1) << picture.file;
            }
    }

    TEST(HintPictures, OnlyTheScenesAskedForAreTaken)
    {
        const std::vector<std::string> unknown = {"no-such-scene"};
        EXPECT_TRUE(HintPictureRun(unknown).IsDone());
        const std::vector<std::string> known = {"chromatic-aberration"};
        const HintPictureRun run(known);
        ASSERT_FALSE(run.IsDone());
        EXPECT_EQ(run.GetScene().key, "chromatic-aberration");
    }
}
