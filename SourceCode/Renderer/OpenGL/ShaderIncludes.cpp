#include "Renderer/OpenGL/ShaderIncludes.h"

#include "Core/Files/FileSystem.h"

#include <algorithm>
#include <format>
#include <optional>
#include <string_view>

namespace Abomination::Renderer
{
    namespace
    {
        // Deeper than any real chain of headers: a deeper one is a loop the "read once" rule did not catch.
        constexpr int MaximumIncludeDepth = 32;

        // The name of a line #include "name" (spaces allowed before and between), or nothing for any other line. Only
        // quotes: <name> is not used by shaders.
        std::string_view FindIncludeName(std::string_view line)
        {
            const std::size_t start = line.find_first_not_of(" \t");
            if (start == std::string_view::npos || line[start] != '#')
                return {};
            std::string_view rest = line.substr(start + 1);
            rest.remove_prefix(std::min(rest.find_first_not_of(" \t"), rest.size()));
            constexpr std::string_view Keyword = "include";
            if (!rest.starts_with(Keyword))
                return {};
            rest.remove_prefix(Keyword.size());
            const std::size_t open = rest.find('"');
            const std::size_t close = open == std::string_view::npos ? open : rest.find('"', open + 1);
            if (close == std::string_view::npos)
                return {};
            return rest.substr(open + 1, close - open - 1);
        }

        struct Expansion
        {
            std::span<const std::filesystem::path> includeDirectories;
            const ShaderFileReader& read;
            ExpandedShader result;
        };

        std::expected<void, std::string> ExpandFile(Expansion& expansion, const std::filesystem::path& path,
                                                    const std::string& text, int depth)
        {
            if (depth > MaximumIncludeDepth)
                return std::unexpected(std::format("Shader includes nested too deeply at \"{}\"", Core::ToUTF8String(path)));
            const auto fileNumber = static_cast<int>(expansion.result.files.size());
            expansion.result.files.push_back(path);

            int lineNumber = 0;
            std::size_t position = 0;
            while (position < text.size())
            {
                std::size_t lineEnd = text.find('\n', position);
                if (lineEnd == std::string::npos)
                    lineEnd = text.size();
                const std::string_view line(text.data() + position, lineEnd - position);
                position = lineEnd + 1;
                ++lineNumber;

                const std::string_view name = FindIncludeName(line);
                if (name.empty())
                {
                    expansion.result.source.append(line);
                    expansion.result.source += '\n';
                    continue;
                }

                // Beside the file, then in the folders of headers; the first that can be read.
                std::vector<std::filesystem::path> candidates = {path.parent_path() / std::filesystem::path(name)};
                for (const std::filesystem::path& directory : expansion.includeDirectories)
                    candidates.push_back(directory / std::filesystem::path(name));
                std::optional<std::filesystem::path> found;
                std::string included;
                for (const std::filesystem::path& candidate : candidates)
                {
                    const std::filesystem::path normal = candidate.lexically_normal();
                    if (std::ranges::find(expansion.result.files, normal) != expansion.result.files.end())
                    {
                        found = normal;
                        break;
                    }
                    if (std::expected<std::string, std::string> read = expansion.read(normal); read.has_value())
                    {
                        found = normal;
                        included = std::move(*read);
                        break;
                    }
                }

                if (!found.has_value())
                {
                    expansion.result.source += std::format("// not found: {}\n", name);
                    continue;
                }
                // Read already: nothing more (its guard would leave it out anyway).
                if (std::ranges::find(expansion.result.files, *found) != expansion.result.files.end())
                {
                    expansion.result.source += std::format("// included already: {}\n", name);
                    continue;
                }

                // "#line L F": the next line is line L of file F. The included file starts at its line 1; after it,
                // this file goes on at the line after the #include.
                const auto includedNumber = static_cast<int>(expansion.result.files.size());
                expansion.result.source += std::format("#line 1 {}\n", includedNumber);
                if (std::expected<void, std::string> expanded = ExpandFile(expansion, *found, included, depth + 1);
                    !expanded.has_value())
                    return expanded;
                expansion.result.source += std::format("#line {} {}\n", lineNumber + 1, fileNumber);
            }
            return {};
        }
    }

    std::expected<ExpandedShader, std::string> ExpandShaderIncludes(
        const std::filesystem::path& path, std::span<const std::filesystem::path> includeDirectories,
        const ShaderFileReader& read)
    {
        const std::filesystem::path normal = path.lexically_normal();
        std::expected<std::string, std::string> text = read(normal);
        if (!text.has_value())
            return std::unexpected(text.error());

        Expansion expansion{.includeDirectories = includeDirectories, .read = read, .result = {}};
        if (std::expected<void, std::string> expanded = ExpandFile(expansion, normal, *text, 0); !expanded.has_value())
            return std::unexpected(expanded.error());
        return std::move(expansion.result);
    }

    std::string DescribeShaderFiles(std::span<const std::filesystem::path> files)
    {
        std::string description = "Files of the shader:";
        for (std::size_t index = 0; index < files.size(); ++index)
            description += std::format("\n  {}: {}", index, Core::ToUTF8String(files[index]));
        return description;
    }
}
