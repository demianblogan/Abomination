#include "Renderer/RenderSettingsFile.h"

#include "Core/Files/SettingsFile.h"
#include "Renderer/RenderSettings.h"

#include <gtest/gtest.h>

namespace Abomination::Renderer
{
    // Saved graphics settings come back the same when the game starts again.
    TEST(RenderSettingsFile, ReadsBackWhatItWrites)
    {
        RenderSettings saved;
        saved.toneMapping = ToneMapping::AgX;
        saved.antiAliasing = AntiAliasing::None;
        saved.upscaling = Upscaling::Bilinear;
        saved.bloom.strength = 0.07f;
        saved.shadows.sunMapSize = 4096;
        saved.motionBlur.isEnabled = true;
        Core::SettingsFile savedFile;
        BindRenderSettings(savedFile, saved);
        const std::string text = savedFile.Write();

        RenderSettings loaded;
        Core::SettingsFile loadedFile;
        BindRenderSettings(loadedFile, loaded);
        const auto read = loadedFile.Read(text);
        ASSERT_TRUE(read.has_value()) << read.error();
        EXPECT_EQ(loaded.toneMapping, ToneMapping::AgX);
        EXPECT_EQ(loaded.antiAliasing, AntiAliasing::None);
        EXPECT_EQ(loaded.upscaling, Upscaling::Bilinear);
        EXPECT_FLOAT_EQ(loaded.bloom.strength, 0.07f);
        EXPECT_EQ(loaded.shadows.sunMapSize, 4096);
        EXPECT_TRUE(loaded.motionBlur.isEnabled);
    }

    // A debug view is never saved: the game must not start in wireframe.
    TEST(RenderSettingsFile, LeavesOutDebugViews)
    {
        RenderSettings settings;
        Core::SettingsFile file;
        BindRenderSettings(file, settings);
        const std::string text = file.Write();
        EXPECT_EQ(text.find("wireframe"), std::string::npos);
        EXPECT_EQ(text.find("shading"), std::string::npos);
        EXPECT_NE(text.find("bloom.strength = "), std::string::npos);
    }
}
