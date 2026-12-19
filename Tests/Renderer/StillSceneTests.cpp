#include "Renderer/StillScene.h"

#include <gtest/gtest.h>

namespace Abomination::Renderer
{
    namespace
    {
        constexpr int Width = 1280;
        constexpr int Height = 720;
        const glm::mat4 View(1.0f);
    }

    TEST(StillScene, AMovingSceneRunsEveryPass)
    {
        StillScene scene;
        for (int frame = 0; frame < 3; ++frame)
        {
            scene.BeginFrame(false, RenderSettings{}, Width, Height, View);
            EXPECT_FALSE(scene.IsStill());
            EXPECT_TRUE(scene.NeedsPass(StillPass::AmbientOcclusion));
            scene.CountPass(StillPass::AmbientOcclusion);
        }
    }

    TEST(StillScene, AStillSceneKeepsAPassAfterItsFrames)
    {
        StillScene scene;
        for (int frame = 0; frame < GetStillPassFrameCount(StillPass::Clouds); ++frame)
        {
            scene.BeginFrame(true, RenderSettings{}, Width, Height, View);
            EXPECT_TRUE(scene.NeedsPass(StillPass::Clouds));
            scene.CountPass(StillPass::Clouds);
        }
        scene.BeginFrame(true, RenderSettings{}, Width, Height, View);
        EXPECT_FALSE(scene.NeedsPass(StillPass::Clouds));
        // A pass that never ran still needs to.
        EXPECT_TRUE(scene.NeedsPass(StillPass::SunShafts));
    }

    TEST(StillScene, ForgetsWhatItKeptWhenTheSettingsChange)
    {
        StillScene scene;
        scene.BeginFrame(true, RenderSettings{}, Width, Height, View);
        scene.CountPass(StillPass::AmbientOcclusion);
        scene.BeginFrame(true, RenderSettings{}, Width, Height, View);
        EXPECT_FALSE(scene.NeedsPass(StillPass::AmbientOcclusion));

        RenderSettings brighter;
        brighter.brightnessStops = 0.5f;
        scene.BeginFrame(true, brighter, Width, Height, View);
        EXPECT_TRUE(scene.NeedsPass(StillPass::AmbientOcclusion));
    }

    TEST(StillScene, ForgetsWhatItKeptWhenTheSizeOrTheCameraChange)
    {
        StillScene scene;
        scene.BeginFrame(true, RenderSettings{}, Width, Height, View);
        scene.CountPass(StillPass::SunShafts);
        scene.BeginFrame(true, RenderSettings{}, Width / 2, Height / 2, View);
        EXPECT_TRUE(scene.NeedsPass(StillPass::SunShafts));

        scene.CountPass(StillPass::SunShafts);
        glm::mat4 moved = View;
        moved[3].x = 0.01f;
        scene.BeginFrame(true, RenderSettings{}, Width / 2, Height / 2, moved);
        EXPECT_TRUE(scene.NeedsPass(StillPass::SunShafts));

        // A camera placed again within the last bits counts as standing.
        scene.CountPass(StillPass::SunShafts);
        glm::mat4 almost = moved;
        almost[3].x += 1e-6f;
        scene.BeginFrame(true, RenderSettings{}, Width / 2, Height / 2, almost);
        EXPECT_FALSE(scene.NeedsPass(StillPass::SunShafts));
    }

    TEST(StillScene, StartsAgainWhenTheSceneStandsStillAgain)
    {
        StillScene scene;
        scene.BeginFrame(true, RenderSettings{}, Width, Height, View);
        scene.CountPass(StillPass::ScreenReflections);
        scene.BeginFrame(false, RenderSettings{}, Width, Height, View);
        scene.BeginFrame(true, RenderSettings{}, Width, Height, View);
        EXPECT_TRUE(scene.NeedsPass(StillPass::ScreenReflections));
    }
}
