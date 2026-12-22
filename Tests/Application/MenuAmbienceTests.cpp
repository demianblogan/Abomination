#include "Application/MenuAmbience.h"

#include <gtest/gtest.h>

#include <cmath>

namespace Abomination
{
    TEST(MenuAmbience, NothingSoundsBeforeTheShortestPause)
    {
        MenuAmbience ambience(1);

        // A minute of frames of a tenth of a second, the first ShortestPause seconds of it silent.
        for (int frame = 0; frame < static_cast<int>(MenuAmbience::ShortestPause * 10.0f) - 1; ++frame)
            EXPECT_EQ(ambience.Update(0.1f), std::nullopt);
    }

    TEST(MenuAmbience, ASoundComesWithinTheLongestPause)
    {
        MenuAmbience ambience(2);

        bool hasSounded = false;
        for (int frame = 0; frame <= static_cast<int>(MenuAmbience::LongestPause * 10.0f) && !hasSounded; ++frame)
            hasSounded = ambience.Update(0.1f).has_value();
        EXPECT_TRUE(hasSounded);
    }

    TEST(MenuAmbience, TheSoundsAreSpacedByAPauseEachTime)
    {
        MenuAmbience ambience(3);

        // The times of the sounds over ten minutes: every gap within the pauses (to a frame).
        float time = 0.0f;
        float lastSound = 0.0f;
        int soundCount = 0;
        for (int frame = 0; frame < 6000; ++frame)
        {
            time += 0.1f;
            if (ambience.Update(0.1f).has_value())
            {
                const float gap = time - lastSound;
                EXPECT_GE(gap, MenuAmbience::ShortestPause - 0.11f);
                EXPECT_LE(gap, MenuAmbience::LongestPause + 0.11f);
                lastSound = time;
                ++soundCount;
            }
        }
        EXPECT_GE(soundCount, 600.0f / MenuAmbience::LongestPause - 1.0f);
    }

    TEST(MenuAmbience, FliesAreCloseAndCrowsFarOnBothSides)
    {
        MenuAmbience ambience(4);

        int flies = 0;
        int crows = 0;
        int lefts = 0;
        int rights = 0;
        for (int call = 0; call < 200; ++call)
        {
            const std::optional<MenuAmbience::Call> sound = ambience.Update(MenuAmbience::LongestPause);
            ASSERT_TRUE(sound.has_value());
            const float side = std::abs(sound->offset.x);
            if (sound->kind == MenuAmbience::Kind::Fly)
            {
                ++flies;
                EXPECT_GE(side, MenuAmbience::FlyNearest);
                EXPECT_LE(side, MenuAmbience::FlyFarthest);
            }
            else
            {
                ++crows;
                // Its distance along the ground, ahead.
                const float distance = std::hypot(sound->offset.x, sound->offset.z);
                EXPECT_GE(distance, MenuAmbience::CrowNearest - 0.01f);
                EXPECT_LE(distance, MenuAmbience::CrowFarthest + 0.01f);
                EXPECT_GT(sound->offset.z, 0.0f);
            }
            (sound->offset.x < 0.0f ? lefts : rights) += 1;
        }
        // Both kinds and both sides come, about as often (at random: far from the exact half is allowed).
        EXPECT_GT(flies, 50);
        EXPECT_GT(crows, 50);
        EXPECT_GT(lefts, 50);
        EXPECT_GT(rights, 50);
    }

    TEST(MenuAmbience, RestartingWaitsAWholePauseAgain)
    {
        MenuAmbience ambience(5);

        // Almost at the end of the shortest pause, then the menu is shown again.
        for (int frame = 0; frame < static_cast<int>(MenuAmbience::ShortestPause * 10.0f) - 1; ++frame)
            static_cast<void>(ambience.Update(0.1f));
        ambience.Restart();
        for (int frame = 0; frame < static_cast<int>(MenuAmbience::ShortestPause * 10.0f) - 1; ++frame)
            EXPECT_EQ(ambience.Update(0.1f), std::nullopt);
    }
}
