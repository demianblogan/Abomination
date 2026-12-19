#include "UI/LanguageOptionRows.h"

#include "Core/Files/SettingsFile.h"

#include <gtest/gtest.h>

namespace Abomination::UI
{
    TEST(LanguageOptionRows, EnglishIsTheOnlyLanguageYet)
    {
        GameOptions options;
        const OptionRowView view = DescribeLanguageRow(0, options);
        EXPECT_EQ(view.text, "ENGLISH");
        EXPECT_FALSE(view.canDecrease);
        EXPECT_FALSE(view.canIncrease);
        EXPECT_FALSE(ChangeLanguageRow(0, 1, true, options));
    }

    TEST(LanguageOptionRows, IsWrittenAndReadBack)
    {
        GameOptions written;
        Core::SettingsFile writer;
        BindGameOptions(writer, written);
        const std::string text = writer.Write();
        EXPECT_NE(text.find("language = english"), std::string::npos);

        GameOptions read;
        Core::SettingsFile reader;
        BindGameOptions(reader, read);
        ASSERT_TRUE(reader.Read(text).has_value());
        EXPECT_EQ(read.language, Language::English);
    }
}
