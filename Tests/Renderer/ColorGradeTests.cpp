#include "Renderer/ColorGrade.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

namespace Abomination::Renderer
{
    TEST(ColorGrade, NeutralGradeChangesNothing)
    {
        const ColorGrade neutral;
        for (const glm::vec3 color :
             {glm::vec3(0.0f), glm::vec3(1.0f), glm::vec3(0.2f, 0.5f, 0.9f), glm::vec3(0.7f, 0.1f, 0.3f)})
        {
            const glm::vec3 graded = ApplyColorGrade(neutral, color);
            EXPECT_NEAR(graded.r, color.r, 1e-6f);
            EXPECT_NEAR(graded.g, color.g, 1e-6f);
            EXPECT_NEAR(graded.b, color.b, 1e-6f);
        }
    }

    TEST(ColorGrade, NoSaturationMakesGrey)
    {
        ColorGrade grade;
        grade.saturation = 0.0f;
        const glm::vec3 graded = ApplyColorGrade(grade, glm::vec3(0.8f, 0.2f, 0.4f));
        EXPECT_NEAR(graded.r, graded.g, 1e-6f);
        EXPECT_NEAR(graded.g, graded.b, 1e-6f);
    }

    TEST(ColorGrade, WarmerIsRedderAndLessBlue)
    {
        ColorGrade grade;
        grade.temperature = 1.0f;
        const glm::vec3 graded = ApplyColorGrade(grade, glm::vec3(0.5f));
        EXPECT_GT(graded.r, 0.5f);
        EXPECT_LT(graded.b, 0.5f);
    }

    TEST(ColorGrade, FadeLiftsBlackAndKeepsWhite)
    {
        ColorGrade grade;
        grade.fade = 0.1f;
        EXPECT_NEAR(ApplyColorGrade(grade, glm::vec3(0.0f)).r, 0.1f, 1e-6f);
        EXPECT_NEAR(ApplyColorGrade(grade, glm::vec3(1.0f)).r, 1.0f, 1e-6f);
    }

    TEST(ColorGrade, ShadowsColorTintsBlackNotWhite)
    {
        ColorGrade grade;
        grade.shadowsColor = glm::vec3(0.5f, 0.7f, 0.5f);
        grade.shadowsStrength = 1.0f;
        EXPECT_NEAR(ApplyColorGrade(grade, glm::vec3(0.0f)).g, 0.2f, 1e-6f);
        EXPECT_NEAR(ApplyColorGrade(grade, glm::vec3(1.0f)).g, 1.0f, 1e-6f);
    }

    TEST(ColorGrade, TableHoldsTheGradeOfItsCorners)
    {
        ColorGrade grade;
        grade.contrast = 1.3f;
        const std::vector<float> table = BuildColorGradeTable(grade);
        constexpr std::size_t Size = ColorGradeTableSize;
        ASSERT_EQ(table.size(), Size * Size * Size * 4);

        // The entry of pure red: red the last along x, green and blue the first.
        const glm::vec3 red = ApplyColorGrade(grade, glm::vec3(1.0f, 0.0f, 0.0f));
        const std::size_t index = (Size - 1) * 4;
        EXPECT_FLOAT_EQ(table[index], red.r);
        EXPECT_FLOAT_EQ(table[index + 1], red.g);
        EXPECT_FLOAT_EQ(table[index + 3], 1.0f);
    }

    TEST(ColorGrade, ParsesAFile)
    {
        const std::expected<ColorGrade, std::string> grade = ParseColorGrade(
            "# purgatory\n\ntemperature = -0.2\r\nshadows_color = 0.4 0.55 0.5\n  saturation=0.8  \n");
        ASSERT_TRUE(grade.has_value()) << grade.error();
        EXPECT_FLOAT_EQ(grade->temperature, -0.2f);
        EXPECT_FLOAT_EQ(grade->shadowsColor.g, 0.55f);
        EXPECT_FLOAT_EQ(grade->saturation, 0.8f);
        EXPECT_FLOAT_EQ(grade->contrast, 1.0f);
    }

    TEST(ColorGrade, RejectsUnknownNamesAndBadNumbers)
    {
        EXPECT_FALSE(ParseColorGrade("brightness = 2\n").has_value());
        EXPECT_FALSE(ParseColorGrade("shadows_color = 0.4 0.5\n").has_value());
        EXPECT_FALSE(ParseColorGrade("contrast = high\n").has_value());
        EXPECT_FALSE(ParseColorGrade("contrast 1.2\n").has_value());
    }
}
