#include "Renderer/OpenGL/ShaderIncludes.h"

#include <gtest/gtest.h>

#include <array>
#include <map>
#include <string>

namespace Abomination::Renderer
{
    namespace
    {
        // Files that exist only in memory: a path, its text.
        ShaderFileReader ReaderOf(std::map<std::filesystem::path, std::string> files)
        {
            return [files = std::move(files)](const std::filesystem::path& path) -> std::expected<std::string, std::string>
            {
                const auto found = files.find(path);
                if (found == files.end())
                    return std::unexpected("no file " + path.generic_string());
                return found->second;
            };
        }
    }

    TEST(ShaderIncludes, IncludedFileTakesThePlaceOfItsLine)
    {
        const ShaderFileReader read = ReaderOf({{"Shaders/A.comp", "#version 460\n#include \"B.h\"\nvoid main() {}\n"},
                                                {"Shaders/B.h", "int b;\n"}});

        const std::expected<ExpandedShader, std::string> shader = ExpandShaderIncludes("Shaders/A.comp", {}, read);

        ASSERT_TRUE(shader.has_value());
        // #line 1 1: file 1 (B.h) starts; #line 3 0: file 0 goes on at its line 3.
        EXPECT_EQ(shader->source, "#version 460\n#line 1 1\nint b;\n#line 3 0\nvoid main() {}\n");
        ASSERT_EQ(shader->files.size(), 2u);
        EXPECT_EQ(shader->files[1], std::filesystem::path("Shaders/B.h"));
    }

    TEST(ShaderIncludes, FileIsLookedForInTheFoldersOfHeadersToo)
    {
        const ShaderFileReader read = ReaderOf({{"Shaders/A.comp", "#  include  \"fsr/C.h\"\n"},
                                                {"Headers/fsr/C.h", "#include \"D.h\"\n"},
                                                {"Headers/fsr/D.h", "int d;\n"}});
        const std::array<std::filesystem::path, 1> folders{"Headers"};

        const std::expected<ExpandedShader, std::string> shader = ExpandShaderIncludes("Shaders/A.comp", folders, read);

        ASSERT_TRUE(shader.has_value());
        // D.h is found beside C.h, which includes it.
        EXPECT_NE(shader->source.find("int d;\n"), std::string::npos);
        EXPECT_EQ(shader->files.size(), 3u);
    }

    TEST(ShaderIncludes, FileIncludedTwiceIsPutInTwiceWithOneNumber)
    {
        // As in ffx_fsr3upscaler_rcas.h: the same header in both branches of an #if, only one of which is taken.
        const ShaderFileReader read =
            ReaderOf({{"A.comp", "#if X\n#include \"B.h\"\n#else\n#include \"B.h\"\n#endif\n"}, {"B.h", "int b;\n"}});

        const std::expected<ExpandedShader, std::string> shader = ExpandShaderIncludes("A.comp", {}, read);

        ASSERT_TRUE(shader.has_value());
        EXPECT_NE(shader->source.find("int b;"), shader->source.rfind("int b;"));
        EXPECT_EQ(shader->files.size(), 2u);
        EXPECT_EQ(shader->source.find("#line 1 2"), std::string::npos);
    }

    TEST(ShaderIncludes, LoopOfIncludesIsAnError)
    {
        const ShaderFileReader read = ReaderOf({{"A.comp", "#include \"B.h\"\n"}, {"B.h", "#include \"A.comp\"\n"}});

        EXPECT_FALSE(ExpandShaderIncludes("A.comp", {}, read).has_value());
    }

    TEST(ShaderIncludes, MissingFileBecomesAComment)
    {
        const ShaderFileReader read = ReaderOf({{"A.comp", "#include \"ffx_core_hlsl.h\"\r\nint a;\r\n"}});

        const std::expected<ExpandedShader, std::string> shader = ExpandShaderIncludes("A.comp", {}, read);

        ASSERT_TRUE(shader.has_value());
        EXPECT_EQ(shader->source, "// not found: ffx_core_hlsl.h\nint a;\r\n");
    }

    TEST(ShaderIncludes, MissingShaderIsAnError)
    {
        EXPECT_FALSE(ExpandShaderIncludes("A.comp", {}, ReaderOf({})).has_value());
    }
}
