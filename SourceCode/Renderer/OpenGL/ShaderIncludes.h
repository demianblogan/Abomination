#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace Abomination::Renderer
{
    // Reads one file of a shader: its text, or why it could not be read. A function, so the tests can give files that are
    // not on the disk.
    using ShaderFileReader = std::function<std::expected<std::string, std::string>(const std::filesystem::path&)>;

    // A shader and every file it includes, as one text for the compiler (GLSL itself has no #include).
    struct ExpandedShader
    {
        std::string source;
        // Every file once, in the order they were first read, the shader itself first: the number of a file here is the
        // number the compiler names it by in its log ("2(17)": file 2, line 17), see the #line lines below.
        std::vector<std::filesystem::path> files;
    };

    // Puts the file each line #include "name" names in place of that line, and so on inside it. The name is looked for
    // beside the file that includes it, then in each of includeDirectories. A #line line after each piece tells the
    // compiler which file and line it comes from, so its log points into the right file.
    //
    // A file that is not found is no error here: its line becomes a comment. The large shared headers (FidelityFX) include
    // files of other languages under #if (the HLSL version, the CPU version) that a GLSL shader never takes; this does not
    // evaluate #if, so it cannot tell, and if such a file is ever needed, the compiler fails on what is missing in its
    // place. For the same reason a file is put in every time it is included, as a real preprocessor does: an #include
    // inside an #if that is not taken must not use it up for the one after it. The headers guard themselves against being
    // put in twice (#ifndef ..._H); a loop of includes is an error once it is nested too deeply.
    [[nodiscard]] std::expected<ExpandedShader, std::string> ExpandShaderIncludes(
        const std::filesystem::path& path, std::span<const std::filesystem::path> includeDirectories,
        const ShaderFileReader& read);

    // The list of the files of an expanded shader, one per line with its number, to put after a log of the compiler.
    [[nodiscard]] std::string DescribeShaderFiles(std::span<const std::filesystem::path> files);
}
