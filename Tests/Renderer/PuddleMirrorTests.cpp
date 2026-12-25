#include "Renderer/PuddleMirror.h"

#include <gtest/gtest.h>

#include <array>

namespace Abomination::Renderer
{
    namespace
    {
        // The eyes 2 m over the ground at 0, a dog 6 m ahead (-z), its middle 0.5 m over it: the way to the mirrored dog
        // meets the ground at 2 / (2 + 0.5) of 6 m = 4.8 m ahead.
        constexpr glm::vec3 Eyes(0.0f, 2.0f, 0.0f);
        constexpr glm::vec3 Dog(0.0f, 0.5f, -6.0f);
    }

    TEST(PuddleMirror, CreatureIsSeenInThePuddleWhereItsReflectionLies)
    {
        const std::array puddles = {
            PuddleMirror{.center = {5.0f, 0.0f, -4.8f}, .radius = 1.0f},
            PuddleMirror{.center = {0.0f, 0.0f, -4.5f}, .radius = 1.0f},
        };
        EXPECT_EQ(FindPuddleReflecting(puddles, Eyes, Dog, 0.7f), 1u);
    }

    TEST(PuddleMirror, PuddleOffTheWayOrBehindTheCreatureReflectsNothing)
    {
        const std::array puddles = {
            PuddleMirror{.center = {0.0f, 0.0f, -9.0f}, .radius = 1.0f},
            PuddleMirror{.center = {3.0f, 0.0f, -4.8f}, .radius = 1.0f},
        };
        EXPECT_FALSE(FindPuddleReflecting(puddles, Eyes, Dog, 0.7f).has_value());
    }

    TEST(PuddleMirror, PuddleOverTheEyesOrTheCreatureReflectsNothing)
    {
        const std::array puddles = {PuddleMirror{.center = {0.0f, 1.0f, -4.8f}, .radius = 10.0f}};
        EXPECT_FALSE(FindPuddleReflecting(puddles, Eyes, Dog, 0.7f).has_value());
    }
}
