#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <bitset>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace Abomination::Renderer
{
    // An OpenGL shader program: a vertex shader and a fragment shader compiled and linked together (or one compute shader).
    // The program is deleted in the destructor. Move-only: two objects must never delete the same program.
    class GLShaderProgram
    {
    public:
        // Compiles both shaders from source code and links them. debugName appears in error messages
        // and in graphics debuggers (RenderDoc, Nsight). On failure returns the compiler or linker log.
        [[nodiscard]] static std::expected<GLShaderProgram, std::string> Create(std::string_view vertexShaderSource,
                                                                                std::string_view fragmentShaderSource,
                                                                                std::string_view debugName);

        // Reads both shaders from files and calls Create(). The debug name is made of the file names. defines are names
        // defined in both shaders (see InsertDefines): a variant of the same files, such as the Lit shader of a surface
        // without cut-outs ("OPAQUE").
        [[nodiscard]] static std::expected<GLShaderProgram, std::string> CreateFromFiles(
            const std::filesystem::path& vertexShaderPath, const std::filesystem::path& fragmentShaderPath,
            std::span<const std::string> defines = {});

        // The source with a line "#define NAME" for every name of defines, right after its first line (the #version line,
        // which must come first in GLSL), so the shader can ask #ifdef NAME. Lines of the compiler log after it are then
        // that many lines further down than in the file. Needs no OpenGL, so it can be tested.
        [[nodiscard]] static std::string InsertDefines(std::string_view source, std::span<const std::string> defines);

        // A compute program: one compute shader, which the GPU runs not for vertices or pixels but for a grid of work it is
        // given (glDispatchCompute), writing its results into images. Read from a file; the debug name is its file name.
        // Its #include lines are filled in (see ExpandShaderIncludes), looked for beside it and in includeDirectories;
        // defines as in CreateFromFiles.
        [[nodiscard]] static std::expected<GLShaderProgram, std::string> CreateComputeFromFile(
            const std::filesystem::path& computeShaderPath, std::span<const std::filesystem::path> includeDirectories = {},
            std::span<const std::string> defines = {});

        GLShaderProgram(const GLShaderProgram&) = delete;
        GLShaderProgram& operator=(const GLShaderProgram&) = delete;

        GLShaderProgram(GLShaderProgram&& other) noexcept;
        GLShaderProgram& operator=(GLShaderProgram&& other) noexcept;

        ~GLShaderProgram();

        // Makes this program the one that processes the next draw calls.
        void Use() const;

        // Sets a uniform of this program: a value that is the same for all vertices of a draw call (a mat4, a vec2, a
        // float or a bool). location must match layout(location = N) of the uniform in the shader. A location the program does
        // not have (the compiler left the uniform out of this variant) is skipped.
        void SetUniform(std::uint32_t location, const glm::mat4& value) const;
        void SetUniform(std::uint32_t location, const glm::vec2& value) const;
        void SetUniform(std::uint32_t location, const glm::vec3& value) const;
        void SetUniform(std::uint32_t location, const glm::vec4& value) const;
        void SetUniform(std::uint32_t location, float value) const;
        void SetUniform(std::uint32_t location, bool value) const;
        void SetUniform(std::uint32_t location, int value) const;
        // An array of ints from its first element's location on (int name[N] in the shader).
        void SetUniform(std::uint32_t location, std::span<const int> values) const;
        // An array of vec4 from its first element's location on (vec4 name[N] in the shader).
        void SetUniform(std::uint32_t location, std::span<const glm::vec4> values) const;

    private:
        explicit GLShaderProgram(std::uint32_t programID) noexcept;

        // Whether the program has a uniform at location (see m_activeUniforms).
        [[nodiscard]] bool IsActive(std::uint32_t location) const noexcept;

        // The name OpenGL gave the program. 0 means "no program" (a moved-from object).
        std::uint32_t m_programID = 0;

        // The locations of the uniforms the program has (the highest of ShaderInterface.h is below 128): SetUniform skips
        // the others, which the compiler left out of this variant of the shader.
        std::bitset<128> m_activeUniforms;
    };
}
