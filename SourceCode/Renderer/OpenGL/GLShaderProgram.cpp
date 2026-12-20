#include "Renderer/OpenGL/GLShaderProgram.h"

#include "Core/Files/FileSystem.h"
#include "Renderer/OpenGL/GLCommandCounts.h"
#include "Renderer/OpenGL/ShaderIncludes.h"

#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>

#include <array>
#include <format>
#include <utility>

namespace Abomination::Renderer
{
    // The ID is stored as std::uint32_t, so the header does not need GLAD. Both types must be the same size.
    static_assert(sizeof(GLuint) == sizeof(std::uint32_t));

    namespace
    {
        // The compiler and linker write their messages (errors, warnings) into a log stored with the object.
        std::string GetShaderInfoLog(GLuint shaderID)
        {
            GLint logLength = 0;
            glGetShaderiv(shaderID, GL_INFO_LOG_LENGTH, &logLength);

            // The length counts the zero at the end of the text; the length written does not, so the string is cut to it.
            // Otherwise the zero would end up in the log file.
            std::string log(static_cast<std::size_t>(logLength), '\0');
            GLsizei writtenLength = 0;
            glGetShaderInfoLog(shaderID, logLength, &writtenLength, log.data());
            log.resize(static_cast<std::size_t>(writtenLength));

            return log;
        }

        std::string GetProgramInfoLog(GLuint programID)
        {
            GLint logLength = 0;
            glGetProgramiv(programID, GL_INFO_LOG_LENGTH, &logLength);

            // Cut to the length written, without the zero at the end (see GetShaderInfoLog).
            std::string log(static_cast<std::size_t>(logLength), '\0');
            GLsizei writtenLength = 0;
            glGetProgramInfoLog(programID, logLength, &writtenLength, log.data());
            log.resize(static_cast<std::size_t>(writtenLength));

            return log;
        }

        // Compiles one shader stage (GL_VERTEX_SHADER, GL_FRAGMENT_SHADER or GL_COMPUTE_SHADER). The driver compiles GLSL
        // itself, while the game is running; errors are known only now, not when the game is built.
        std::expected<GLuint, std::string> CompileShader(GLenum stage, std::string_view source, std::string_view debugName)
        {
            const GLuint shaderID = glCreateShader(stage);

            // glShaderSource accepts an array of strings; we pass one string with an explicit length,
            // so it does not have to end with '\0'.
            const GLchar* sourceText = source.data();
            const GLint sourceLength = static_cast<GLint>(source.size());
            glShaderSource(shaderID, 1, &sourceText, &sourceLength);
            glCompileShader(shaderID);

            GLint compileStatus = GL_FALSE;
            glGetShaderiv(shaderID, GL_COMPILE_STATUS, &compileStatus);
            if (compileStatus == GL_FALSE)
            {
                const std::string log = GetShaderInfoLog(shaderID);
                glDeleteShader(shaderID);

                const std::string_view stageName = stage == GL_VERTEX_SHADER     ? "vertex"
                                                   : stage == GL_FRAGMENT_SHADER ? "fragment"
                                                                                 : "compute";

                return std::unexpected(
                    std::format("Failed to compile the {} shader of \"{}\":\n{}", stageName, debugName, log));
            }

            return shaderID;
        }
    }

    std::expected<GLShaderProgram, std::string> GLShaderProgram::Create(std::string_view vertexShaderSource,
                                                                        std::string_view fragmentShaderSource,
                                                                        std::string_view debugName)
    {
        const std::expected<GLuint, std::string> vertexShaderID =
            CompileShader(GL_VERTEX_SHADER, vertexShaderSource, debugName);
        if (!vertexShaderID.has_value())
            return std::unexpected(vertexShaderID.error());

        const std::expected<GLuint, std::string> fragmentShaderID =
            CompileShader(GL_FRAGMENT_SHADER, fragmentShaderSource, debugName);
        if (!fragmentShaderID.has_value())
        {
            glDeleteShader(*vertexShaderID);

            return std::unexpected(fragmentShaderID.error());
        }

        // Linking connects the stages: the outputs of the vertex shader to the inputs of the fragment shader.
        const GLuint programID = glCreateProgram();
        glAttachShader(programID, *vertexShaderID);
        glAttachShader(programID, *fragmentShaderID);
        glLinkProgram(programID);

        // After linking the program contains the compiled code of both stages, so the shader objects are not needed:
        // they are detached and deleted right away.
        glDetachShader(programID, *vertexShaderID);
        glDetachShader(programID, *fragmentShaderID);
        glDeleteShader(*vertexShaderID);
        glDeleteShader(*fragmentShaderID);

        GLint linkStatus = GL_FALSE;
        glGetProgramiv(programID, GL_LINK_STATUS, &linkStatus);
        if (linkStatus == GL_FALSE)
        {
            const std::string log = GetProgramInfoLog(programID);
            glDeleteProgram(programID);

            return std::unexpected(std::format("Failed to link the shader program \"{}\":\n{}", debugName, log));
        }

        // A human-readable name for the object: it is shown in debug output messages and in graphics debuggers.
        glObjectLabel(GL_PROGRAM, programID, static_cast<GLsizei>(debugName.size()), debugName.data());

        return GLShaderProgram(programID);
    }

    std::expected<GLShaderProgram, std::string> GLShaderProgram::CreateFromFiles(
        const std::filesystem::path& vertexShaderPath, const std::filesystem::path& fragmentShaderPath,
        std::span<const std::string> defines)
    {
        const std::expected<std::string, std::string> vertexShaderSource = Core::ReadTextFile(vertexShaderPath);
        if (!vertexShaderSource.has_value())
            return std::unexpected(vertexShaderSource.error());

        const std::expected<std::string, std::string> fragmentShaderSource = Core::ReadTextFile(fragmentShaderPath);
        if (!fragmentShaderSource.has_value())
            return std::unexpected(fragmentShaderSource.error());

        std::string debugName = std::format("{} + {}", Core::ToUTF8String(vertexShaderPath.filename()),
                                            Core::ToUTF8String(fragmentShaderPath.filename()));
        for (const std::string& define : defines)
            debugName += " #" + define;

        return Create(InsertDefines(*vertexShaderSource, defines), InsertDefines(*fragmentShaderSource, defines),
                      debugName);
    }

    std::string GLShaderProgram::InsertDefines(std::string_view source, std::span<const std::string> defines)
    {
        if (defines.empty())
            return std::string(source);

        // After the first line break; a source of one line gets one.
        const std::size_t lineEnd = source.find('\n');
        std::string result = lineEnd == std::string_view::npos ? std::string(source) + "\n"
                                                                : std::string(source.substr(0, lineEnd + 1));
        for (const std::string& define : defines)
            result += "#define " + define + "\n";
        if (lineEnd != std::string_view::npos)
            result += source.substr(lineEnd + 1);
        return result;
    }

    std::expected<GLShaderProgram, std::string> GLShaderProgram::CreateComputeFromFile(
        const std::filesystem::path& computeShaderPath, std::span<const std::filesystem::path> includeDirectories,
        std::span<const std::string> defines)
    {
        const std::expected<ExpandedShader, std::string> shader =
            ExpandShaderIncludes(computeShaderPath, includeDirectories, &Core::ReadTextFile);
        if (!shader.has_value())
            return std::unexpected(shader.error());

        const std::string debugName = Core::ToUTF8String(computeShaderPath.filename());
        const std::expected<GLuint, std::string> shaderID =
            CompileShader(GL_COMPUTE_SHADER, InsertDefines(shader->source, defines), debugName);
        if (!shaderID.has_value())
        {
            // A log of a shader made of several files names them by number; the list says which is which.
            if (shader->files.size() > 1)
                return std::unexpected(shaderID.error() + "\n" + DescribeShaderFiles(shader->files));
            return std::unexpected(shaderID.error());
        }

        // Linked alone: a compute program has no other stages.
        const GLuint programID = glCreateProgram();
        glAttachShader(programID, *shaderID);
        glLinkProgram(programID);
        glDetachShader(programID, *shaderID);
        glDeleteShader(*shaderID);

        GLint linkStatus = GL_FALSE;
        glGetProgramiv(programID, GL_LINK_STATUS, &linkStatus);
        if (linkStatus == GL_FALSE)
        {
            const std::string log = GetProgramInfoLog(programID);
            glDeleteProgram(programID);
            return std::unexpected(std::format("Failed to link the shader program \"{}\":\n{}", debugName, log));
        }
        glObjectLabel(GL_PROGRAM, programID, static_cast<GLsizei>(debugName.size()), debugName.data());
        return GLShaderProgram(programID);
    }

    GLShaderProgram::GLShaderProgram(std::uint32_t programID) noexcept
        : m_programID(programID)
    {
        // The uniforms the program really has. The compiler leaves out a uniform the variant of a shader never reads
        // (Lit#OPAQUE#LIGHTMAPPED reads no light of the sun or the lamps), and setting one by its location then is an
        // OpenGL error: the Intel driver reported it some 40 times a frame for every face of the level, and went through
        // its path of errors every time. glGetProgramResourceiv gives the location and the number of elements of every
        // active uniform (an array of N takes N locations from its own); a uniform of a block has no location (-1).
        GLint uniformCount = 0;
        glGetProgramInterfaceiv(programID, GL_UNIFORM, GL_ACTIVE_RESOURCES, &uniformCount);
        for (GLint uniform = 0; uniform < uniformCount; ++uniform)
        {
            constexpr std::array<GLenum, 2> Properties = {GL_LOCATION, GL_ARRAY_SIZE};
            std::array<GLint, 2> values{};
            glGetProgramResourceiv(programID, GL_UNIFORM, static_cast<GLuint>(uniform),
                                   static_cast<GLsizei>(Properties.size()), Properties.data(),
                                   static_cast<GLsizei>(values.size()), nullptr, values.data());
            const GLint location = values[0];
            for (GLint element = 0; location >= 0 && element < values[1]; ++element)
                if (static_cast<std::size_t>(location + element) < m_activeUniforms.size())
                    m_activeUniforms.set(static_cast<std::size_t>(location + element));
        }
    }

    GLShaderProgram::GLShaderProgram(GLShaderProgram&& other) noexcept
        : m_programID(std::exchange(other.m_programID, 0))
        , m_activeUniforms(other.m_activeUniforms)
    {}

    GLShaderProgram& GLShaderProgram::operator=(GLShaderProgram&& other) noexcept
    {
        if (this != &other)
        {
            // glDelete* functions ignore the ID 0, so a moved-from object needs no special check.
            glDeleteProgram(m_programID);
            m_programID = std::exchange(other.m_programID, 0);
            m_activeUniforms = other.m_activeUniforms;
        }

        return *this;
    }

    GLShaderProgram::~GLShaderProgram()
    {
        glDeleteProgram(m_programID);
    }

    bool GLShaderProgram::IsActive(std::uint32_t location) const noexcept
    {
        return location < m_activeUniforms.size() && m_activeUniforms.test(location);
    }

    void GLShaderProgram::Use() const
    {
        CountProgramChange();
        glUseProgram(m_programID);
    }

    void GLShaderProgram::SetUniform(std::uint32_t location, const glm::mat4& value) const
    {
        if (!IsActive(location))
            return;
        // Direct State Access: sets the uniform of this program by its ID, the program does not have to be in use.
        // (The old way: glUseProgram(id) first, then glUniformMatrix4fv.)
        // 1 - one matrix; GL_FALSE - do not transpose: glm already stores matrices column by column, as OpenGL expects;
        // glm::value_ptr - a pointer to the 16 floats of the matrix.
        glProgramUniformMatrix4fv(m_programID, static_cast<GLint>(location), 1, GL_FALSE, glm::value_ptr(value));
    }

    void GLShaderProgram::SetUniform(std::uint32_t location, const glm::vec2& value) const
    {
        if (!IsActive(location))
            return;
        glProgramUniform2f(m_programID, static_cast<GLint>(location), value.x, value.y);
    }

    void GLShaderProgram::SetUniform(std::uint32_t location, const glm::vec3& value) const
    {
        if (!IsActive(location))
            return;
        glProgramUniform3f(m_programID, static_cast<GLint>(location), value.x, value.y, value.z);
    }

    void GLShaderProgram::SetUniform(std::uint32_t location, const glm::vec4& value) const
    {
        if (!IsActive(location))
            return;
        glProgramUniform4f(m_programID, static_cast<GLint>(location), value.x, value.y, value.z, value.w);
    }

    void GLShaderProgram::SetUniform(std::uint32_t location, float value) const
    {
        if (!IsActive(location))
            return;
        glProgramUniform1f(m_programID, static_cast<GLint>(location), value);
    }

    void GLShaderProgram::SetUniform(std::uint32_t location, bool value) const
    {
        if (!IsActive(location))
            return;
        // GLSL has no function for bools: a bool uniform is set as an integer, 0 or 1.
        glProgramUniform1i(m_programID, static_cast<GLint>(location), value ? 1 : 0);
    }

    void GLShaderProgram::SetUniform(std::uint32_t location, int value) const
    {
        if (!IsActive(location))
            return;
        glProgramUniform1i(m_programID, static_cast<GLint>(location), value);
    }

    void GLShaderProgram::SetUniform(std::uint32_t location, std::span<const int> values) const
    {
        if (!IsActive(location))
            return;
        glProgramUniform1iv(m_programID, static_cast<GLint>(location), static_cast<GLsizei>(values.size()), values.data());
    }

    void GLShaderProgram::SetUniform(std::uint32_t location, std::span<const glm::vec4> values) const
    {
        if (!IsActive(location))
            return;
        glProgramUniform4fv(m_programID, static_cast<GLint>(location), static_cast<GLsizei>(values.size()),
                            glm::value_ptr(values.front()));
    }
}
