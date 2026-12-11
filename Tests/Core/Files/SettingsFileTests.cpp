#include "Core/Files/SettingsFile.h"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace Abomination::Core
{
    namespace
    {
        enum class Shape
        {
            Circle,
            Square,
        };

        constexpr std::array<std::string_view, 2> ShapeNames = {"circle", "square"};

        // A settings file with one variable of every kind, the variables kept next to it.
        struct Settings
        {
            float speed = 1.0f;
            int count = 2;
            bool isOn = false;
            glm::vec3 color{0.5f};
            Shape shape = Shape::Circle;
            SettingsFile file;

            Settings()
            {
                file.Bind("speed", speed);
                file.Bind("count", count);
                file.Bind("on", isOn);
                file.Bind("color", color);
                file.Bind("shape", shape, ShapeNames);
            }
        };
    }

    TEST(SettingsFile, ReadsEveryKindAndKeepsWhatIsLeftOut)
    {
        Settings settings;
        const auto read = settings.file.Read("# a comment\r\n\r\nspeed = -0.25\r\n  on=true \ncolor = 0.1 0.2 0.3\n"
                                             "shape = square");
        ASSERT_TRUE(read.has_value()) << read.error();
        EXPECT_FLOAT_EQ(settings.speed, -0.25f);
        EXPECT_TRUE(settings.isOn);
        EXPECT_FLOAT_EQ(settings.color.y, 0.2f);
        EXPECT_EQ(settings.shape, Shape::Square);
        EXPECT_EQ(settings.count, 2);
    }

    TEST(SettingsFile, RejectsWhatItCannotRead)
    {
        Settings settings;
        EXPECT_FALSE(settings.file.Read("brightness = 2").has_value());
        EXPECT_FALSE(settings.file.Read("color = 0.1 0.2").has_value());
        EXPECT_FALSE(settings.file.Read("count = 1.5").has_value());
        EXPECT_FALSE(settings.file.Read("on = yes").has_value());
        EXPECT_FALSE(settings.file.Read("shape = triangle").has_value());
        EXPECT_FALSE(settings.file.Read("speed 2").has_value());

        const auto read = settings.file.Read("speed = 2\n\nbrightness = 2\n");
        ASSERT_FALSE(read.has_value());
        EXPECT_EQ(read.error(), "line 3: unknown name \"brightness\"");
    }

    TEST(SettingsFile, ReadsTextAndListsOfText)
    {
        std::string name;
        std::vector<std::string> levels;
        SettingsFile file;
        file.Bind("name", name);
        file.Bind("levels", levels);
        ASSERT_TRUE(file.Read("name =  Test rooms \nlevels = Maps/A.map,Maps/B.map , \n").has_value());
        EXPECT_EQ(name, "Test rooms");
        ASSERT_EQ(levels.size(), 2u);
        EXPECT_EQ(levels[1], "Maps/B.map");
        EXPECT_EQ(file.Write(), "name = Test rooms\r\nlevels = Maps/A.map, Maps/B.map\r\n");
    }

    // What Write() gives, Read() takes back exactly, and the comment at the top of the old file stays.
    TEST(SettingsFile, WritesWhatItReadsBack)
    {
        Settings written;
        written.speed = 0.1f;
        written.count = -7;
        written.isOn = true;
        written.color = glm::vec3(0.4f, 0.55f, 0.5f);
        written.shape = Shape::Square;
        const std::string text = written.file.Write("# The test settings.\r\n# Second line.\r\nspeed = 3\r\n# not kept\r\n");
        EXPECT_EQ(text, "# The test settings.\r\n# Second line.\r\nspeed = 0.1\r\ncount = -7\r\non = true\r\n"
                        "color = 0.4 0.55 0.5\r\nshape = square\r\n");

        Settings read;
        ASSERT_TRUE(read.file.Read(text).has_value());
        EXPECT_EQ(read.speed, written.speed);
        EXPECT_EQ(read.count, written.count);
        EXPECT_EQ(read.isOn, written.isOn);
        EXPECT_EQ(read.color, written.color);
        EXPECT_EQ(read.shape, written.shape);
    }
}
