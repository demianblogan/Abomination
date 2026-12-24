#include "UI/GameplayOptionRows.h"

#include "Core/Files/SettingsFile.h"

#include <gtest/gtest.h>

namespace Abomination::UI
{
    namespace
    {
        constexpr int ScreenShakeRow = 0;
        constexpr int CrosshairRow = 1;
        constexpr int CrosshairColorRow = 2;
    }

    TEST(GameplayOptionRows, EverythingIsOnByDefault)
    {
        const GameplayOptions options;
        for (const GameplayTab tab : {GameplayTab::View, GameplayTab::HUD})
            for (int row = 0; row < GetGameplayRowCount(tab); ++row)
                if (tab != GameplayTab::HUD || row != CrosshairColorRow)
                    EXPECT_EQ(DescribeGameplayRow(tab, row, options).text, "ON");
        EXPECT_EQ(DescribeGameplayRow(GameplayTab::HUD, CrosshairColorRow, options).text, "WHITE");
        EXPECT_EQ(GetGameplayRowName(GameplayTab::View, 3), "PAIN EFFECTS");
        EXPECT_EQ(GetGameplayRowName(GameplayTab::View, 4), "ITEM OUTLINES");
        EXPECT_TRUE(GetGameplayRowName(GameplayTab::HUD, 4).empty());
    }

    TEST(GameplayOptionRows, TheSwitchesGoRound)
    {
        GameplayOptions options;
        EXPECT_TRUE(ChangeGameplayRow(GameplayTab::View, ScreenShakeRow, 1, true, options));
        EXPECT_FALSE(options.isScreenShakeEnabled);
        EXPECT_FALSE(ChangeGameplayRow(GameplayTab::View, ScreenShakeRow, -1, false, options));
    }

    TEST(GameplayOptionRows, TheColorIsGreyWithoutTheCrosshair)
    {
        GameplayOptions options;
        EXPECT_TRUE(ChangeGameplayRow(GameplayTab::HUD, CrosshairColorRow, 1, false, options));
        EXPECT_EQ(options.crosshairColor, CrosshairColor::Yellow);
        EXPECT_TRUE(ChangeGameplayRow(GameplayTab::HUD, CrosshairRow, -1, false, options));
        EXPECT_TRUE(DescribeGameplayRow(GameplayTab::HUD, CrosshairColorRow, options).isDisabled);
        EXPECT_FALSE(ChangeGameplayRow(GameplayTab::HUD, CrosshairColorRow, 1, false, options));
    }

    TEST(GameplayOptionRows, AreWrittenAndReadBack)
    {
        GameOptions written;
        written.gameplay.arePainEffectsEnabled = false;
        written.gameplay.arePickupOutlinesShown = false;
        written.gameplay.crosshairColor = CrosshairColor::Cyan;
        Core::SettingsFile writer;
        BindGameOptions(writer, written);
        const std::string text = writer.Write();

        GameOptions read;
        Core::SettingsFile reader;
        BindGameOptions(reader, read);
        ASSERT_TRUE(reader.Read(text).has_value());
        EXPECT_EQ(read.gameplay, written.gameplay);
    }
}
