#include "Renderer/OpenGL/GLShaderProgram.h"

#include <gtest/gtest.h>

#include <array>
#include <string>

namespace Abomination::Renderer
{
    // InsertDefines() needs no OpenGL context, so it can be tested without a window.

    TEST(GLShaderProgram, DefinesGoRightAfterTheVersionLine)
    {
        const std::array<std::string, 2> defines{"OPAQUE", "FAST"};

        const std::string source = GLShaderProgram::InsertDefines("#version 460 core\nvoid main() {}\n", defines);

        EXPECT_EQ(source, "#version 460 core\n#define OPAQUE\n#define FAST\nvoid main() {}\n");
    }

    TEST(GLShaderProgram, NoDefinesLeaveTheSourceAsItIs)
    {
        EXPECT_EQ(GLShaderProgram::InsertDefines("#version 460 core\r\nvoid main() {}", {}),
                  "#version 460 core\r\nvoid main() {}");
    }

    TEST(GLShaderProgram, SourceOfOneLineGetsALineBreakBeforeTheDefines)
    {
        const std::array<std::string, 1> defines{"OPAQUE"};

        EXPECT_EQ(GLShaderProgram::InsertDefines("#version 460 core", defines), "#version 460 core\n#define OPAQUE\n");
    }
}
