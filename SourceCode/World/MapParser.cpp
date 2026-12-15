#include "World/MapParser.h"

#include "Core/Files/FileSystem.h"
#include "Core/Threading/ParallelFor.h"

#include <charconv>
#include <cstddef>
#include <format>
#include <optional>
#include <system_error>
#include <utility>

namespace Abomination::World
{
    namespace
    {
        // --- Step 1: cutting the text into tokens ---
        //
        // A token is the smallest meaningful piece of the file: a bracket, a quoted string or a "word" (a number or a
        // texture name). The parser then only deals with tokens and never with single characters or spaces:
        //   ( 48 64 240 ) Crate [ 0 1 0 0 ]   ->   (  48  64  240  )  Crate  [  0  1  0  0  ]

        enum class TokenKind
        {
            Symbol,  // one of { } ( ) [ ]
            String,  // text in double quotes, without the quotes: property keys and values
            Word,    // anything else up to the next space: numbers and texture names
            End,     // the end of the text
        };

        struct Token
        {
            TokenKind kind = TokenKind::End;
            std::string_view text;

            // The line the token starts on, for error messages.
            int line = 1;
        };

        bool IsSymbol(char character)
        {
            return character == '{' || character == '}' || character == '(' || character == ')' || character == '[' ||
                   character == ']';
        }

        bool IsSpace(char character)
        {
            return character == ' ' || character == '\t' || character == '\r' || character == '\n';
        }

        class Tokenizer
        {
        public:
            // firstLine: the line of the file the text starts on (a part of a file, see Parser::ParseBrushAt).
            explicit Tokenizer(std::string_view text, int firstLine = 1) noexcept
                : m_text(text)
                , m_line(firstLine)
            {}

            // Right after the '{' of a block was read: moves past its matching '}' without making tokens of what is
            // inside (blocks inside it, strings and comments are followed, so their braces do not count). Much faster than
            // reading the tokens, for the brushes that are read later (see Parser::ParseMap). False if the text ends first.
            bool SkipBlock()
            {
                int depth = 1;
                while (m_position < m_text.size())
                {
                    const char character = m_text[m_position];
                    if (character == '\n')
                        ++m_line;
                    else if (character == '"')
                    {
                        // A string: up to its closing quote (or the end of the text).
                        for (++m_position; m_position < m_text.size() && m_text[m_position] != '"'; ++m_position)
                            if (m_text[m_position] == '\n')
                                ++m_line;
                    }
                    else if (character == '/' && m_text.substr(m_position, 2) == "//")
                    {
                        // A comment: up to the end of its line; the line break itself is counted in the next round.
                        while (m_position + 1 < m_text.size() && m_text[m_position + 1] != '\n')
                            ++m_position;
                    }
                    else if (character == '{')
                        ++depth;
                    else if (character == '}' && --depth == 0)
                    {
                        ++m_position;
                        return true;
                    }
                    ++m_position;
                }
                return false;
            }

            // Where a token starts in the text.
            [[nodiscard]] std::size_t GetOffset(const Token& token) const noexcept
            {
                return static_cast<std::size_t>(token.text.data() - m_text.data());
            }

            // Reads the next token. A string_view in the token points into the original text, so nothing is copied.
            Token Next()
            {
                SkipSpacesAndComments();

                Token token;
                token.line = m_line;
                if (m_position >= m_text.size())
                    return token;

                const char character = m_text[m_position];
                if (IsSymbol(character))
                {
                    token.kind = TokenKind::Symbol;
                    token.text = m_text.substr(m_position, 1);
                    ++m_position;

                    return token;
                }

                if (character == '"')
                {
                    // Quake maps have no escape sequences in strings: everything up to the next quote is the value.
                    const std::size_t start = m_position + 1;
                    std::size_t end = start;
                    while (end < m_text.size() && m_text[end] != '"')
                    {
                        if (m_text[end] == '\n')
                            ++m_line;
                        ++end;
                    }

                    token.kind = TokenKind::String;
                    token.text = m_text.substr(start, end - start);
                    m_position = end < m_text.size() ? end + 1 : end; // skip the closing quote if there is one

                    return token;
                }

                const std::size_t start = m_position;
                while (m_position < m_text.size() && !IsSpace(m_text[m_position]) && !IsSymbol(m_text[m_position]))
                    ++m_position;

                token.kind = TokenKind::Word;
                token.text = m_text.substr(start, m_position - start);

                return token;
            }

        private:
            // Spaces and line breaks separate tokens; "//" starts a comment up to the end of the line
            // (TrenchBroom writes "// brush 0" and similar notes).
            void SkipSpacesAndComments()
            {
                while (m_position < m_text.size())
                {
                    const char character = m_text[m_position];
                    if (IsSpace(character))
                    {
                        if (character == '\n')
                            ++m_line;
                        ++m_position;
                    }
                    else if (m_text.substr(m_position, 2) == "//")
                    {
                        while (m_position < m_text.size() && m_text[m_position] != '\n')
                            ++m_position;
                    }
                    else
                    {
                        return;
                    }
                }
            }

            std::string_view m_text;
            std::size_t m_position = 0;
            int m_line = 1;
        };

        // --- Step 2: building the structures from tokens ---
        //
        // The parser follows the nesting of the file: a map is a list of entities, an entity is a list of properties and
        // brushes, a brush is a list of faces. Every function reads exactly its own part and returns an error message
        // (with the line number) as soon as the text does not look as expected.

        class Parser
        {
        public:
            explicit Parser(std::string_view text, int firstLine = 1)
                : m_text(text)
                , m_tokenizer(text, firstLine)
            {
                Advance();
            }

            // The map is read in two passes. The first reads the entities and their properties, but only notes where each
            // brush is and steps over it (see Tokenizer::SkipBlock). The second reads the brushes, which are nearly all of
            // the file (30 000 of them in 30 MB), on all cores at once: each from its own place in the text, by the same
            // code, so a mistake is reported as before, with its line. When the file has more than one mistake, the first
            // of them in the file is reported, as a reading from start to end would.
            std::expected<MapData, std::string> ParseMap()
            {
                MapData map;
                std::optional<std::string> entityError;
                while (m_current.kind != TokenKind::End)
                {
                    std::expected<MapEntity, std::string> entity = ParseEntity(map.entities.size());
                    if (!entity.has_value())
                    {
                        entityError = entity.error();
                        break;
                    }

                    map.entities.push_back(std::move(*entity));
                }

                // The brushes noted are in the order of the file; a brush whose entity was not read (a mistake later in
                // it) is still read, for its own mistakes, and then thrown away.
                std::vector<std::optional<std::string>> brushErrors(m_brushes.size());
                Core::ParallelFor(m_brushes.size(), 64, [&](std::size_t index)
                {
                    const BrushPlace& place = m_brushes[index];
                    std::expected<MapBrush, std::string> brush = ParseBrushAt(place.offset, place.line);
                    if (!brush.has_value())
                        brushErrors[index] = std::move(brush.error());
                    else if (place.entity < map.entities.size())
                        map.entities[place.entity].brushes[place.brush] = std::move(*brush);
                });
                for (std::optional<std::string>& error : brushErrors)
                    if (error.has_value())
                        return std::unexpected(std::move(*error));
                if (entityError.has_value())
                    return std::unexpected(std::move(*entityError));

                return map;
            }

        private:
            // Where a brush is in the text (from its '{'), the line it starts on, and where it goes: the entity (its index in
            // the map) and its index among the brushes of the entity.
            struct BrushPlace
            {
                std::size_t offset = 0;
                int line = 1;
                std::size_t entity = 0;
                std::size_t brush = 0;
            };

            // Reads the brush whose '{' is at offset of the text, on line.
            std::expected<MapBrush, std::string> ParseBrushAt(std::size_t offset, int line) const
            {
                Parser parser(m_text.substr(offset), line);
                return parser.ParseBrush();
            }

            // { "key" "value" ... { brush } ... }; entityIndex: its place in the map, for its brushes (see ParseMap).
            std::expected<MapEntity, std::string> ParseEntity(std::size_t entityIndex)
            {
                if (std::expected<void, std::string> opening = ExpectSymbol("{"); !opening.has_value())
                    return std::unexpected(opening.error());

                MapEntity entity;
                while (!IsCurrentSymbol("}"))
                {
                    if (m_current.kind == TokenKind::End)
                        return std::unexpected(MakeError("the entity is not closed with '}'"));

                    if (m_current.kind == TokenKind::String)
                    {
                        // A property is two strings in a row: the key and the value.
                        std::string key(m_current.text);
                        Advance();
                        if (m_current.kind != TokenKind::String)
                            return std::unexpected(MakeError(std::format("the property \"{}\" has no value", key)));

                        entity.properties.insert_or_assign(std::move(key), std::string(m_current.text));
                        Advance();
                    }
                    else if (IsCurrentSymbol("{"))
                    {
                        // A brush: only noted, and read later (see ParseMap). One that never ends is read now, so its
                        // mistake is reported as the reading finds it.
                        const BrushPlace place{.offset = m_tokenizer.GetOffset(m_current), .line = m_current.line,
                                               .entity = entityIndex, .brush = entity.brushes.size()};
                        if (!m_tokenizer.SkipBlock())
                        {
                            const std::expected<MapBrush, std::string> brush = ParseBrushAt(place.offset, place.line);
                            return std::unexpected(brush.has_value() ? MakeError("the brush is not closed with '}'")
                                                                     : brush.error());
                        }
                        m_brushes.push_back(place);
                        entity.brushes.emplace_back();
                        Advance();
                    }
                    else
                    {
                        return std::unexpected(MakeUnexpectedTokenError("a property or a brush"));
                    }
                }
                Advance(); // the closing '}'

                return entity;
            }

            // { face face ... }
            std::expected<MapBrush, std::string> ParseBrush()
            {
                if (std::expected<void, std::string> opening = ExpectSymbol("{"); !opening.has_value())
                    return std::unexpected(opening.error());

                MapBrush brush;
                while (!IsCurrentSymbol("}"))
                {
                    if (m_current.kind == TokenKind::End)
                        return std::unexpected(MakeError("the brush is not closed with '}'"));

                    std::expected<MapFace, std::string> face = ParseFace();
                    if (!face.has_value())
                        return std::unexpected(face.error());

                    brush.faces.push_back(std::move(*face));
                }
                Advance(); // the closing '}'

                return brush;
            }

            // ( x y z ) ( x y z ) ( x y z ) texture [ ux uy uz offsetU ] [ vx vy vz offsetV ] rotation scaleU scaleV
            std::expected<MapFace, std::string> ParseFace()
            {
                MapFace face;
                for (glm::dvec3& point : face.points)
                {
                    std::expected<glm::dvec3, std::string> readPoint = ParsePoint();
                    if (!readPoint.has_value())
                        return std::unexpected(readPoint.error());

                    point = *readPoint;
                }

                if (m_current.kind != TokenKind::Word)
                    return std::unexpected(MakeUnexpectedTokenError("a texture name"));
                face.textureName = std::string(m_current.text);
                Advance();

                // The Valve 220 format writes the texture axes in square brackets. The older Quake format writes plain
                // numbers here instead; Abomination maps are always saved in the Valve format.
                if (!IsCurrentSymbol("["))
                    return std::unexpected(MakeUnexpectedTokenError("'[' (the map must be saved in the Valve 220 format)"));

                std::expected<void, std::string> axes = ParseTextureAxis(face.textureUAxis, face.textureOffsetU);
                if (axes.has_value())
                    axes = ParseTextureAxis(face.textureVAxis, face.textureOffsetV);
                if (!axes.has_value())
                    return std::unexpected(axes.error());

                for (double* value : {&face.textureRotation, &face.textureScaleU, &face.textureScaleV})
                {
                    std::expected<double, std::string> number = ParseNumber();
                    if (!number.has_value())
                        return std::unexpected(number.error());

                    *value = *number;
                }

                return face;
            }

            // ( x y z )
            std::expected<glm::dvec3, std::string> ParsePoint()
            {
                if (std::expected<void, std::string> opening = ExpectSymbol("("); !opening.has_value())
                    return std::unexpected(opening.error());

                glm::dvec3 point(0.0);
                if (std::expected<void, std::string> coordinates = ParseVector(point); !coordinates.has_value())
                    return std::unexpected(coordinates.error());

                if (std::expected<void, std::string> closing = ExpectSymbol(")"); !closing.has_value())
                    return std::unexpected(closing.error());

                return point;
            }

            // [ x y z offset ]
            std::expected<void, std::string> ParseTextureAxis(glm::dvec3& axis, double& offset)
            {
                if (std::expected<void, std::string> opening = ExpectSymbol("["); !opening.has_value())
                    return opening;

                if (std::expected<void, std::string> direction = ParseVector(axis); !direction.has_value())
                    return direction;

                std::expected<double, std::string> readOffset = ParseNumber();
                if (!readOffset.has_value())
                    return std::unexpected(readOffset.error());

                offset = *readOffset;

                return ExpectSymbol("]");
            }

            // Three numbers in a row: the x, y and z of a point or a direction.
            std::expected<void, std::string> ParseVector(glm::dvec3& vector)
            {
                // glm::dvec3::length() is the number of components of the type (3), not the length of a vector.
                for (glm::length_t component = 0; component < glm::dvec3::length(); ++component)
                {
                    std::expected<double, std::string> number = ParseNumber();
                    if (!number.has_value())
                        return std::unexpected(number.error());

                    vector[component] = *number;
                }

                return {};
            }

            std::expected<double, std::string> ParseNumber()
            {
                if (m_current.kind != TokenKind::Word)
                    return std::unexpected(MakeUnexpectedTokenError("a number"));

                // std::from_chars converts text to a number without allocating memory and without depending on the
                // language settings of the system (which could expect "0,5" instead of "0.5").
                double value = 0.0;
                const char* begin = m_current.text.data();
                const char* end = begin + m_current.text.size();
                const std::from_chars_result result = std::from_chars(begin, end, value);
                if (result.ec != std::errc() || result.ptr != end)
                    return std::unexpected(MakeUnexpectedTokenError("a number"));

                Advance();

                return value;
            }

            std::expected<void, std::string> ExpectSymbol(std::string_view symbol)
            {
                if (!IsCurrentSymbol(symbol))
                    return std::unexpected(MakeUnexpectedTokenError(std::format("'{}'", symbol)));

                Advance();

                return {};
            }

            bool IsCurrentSymbol(std::string_view symbol) const
            {
                return m_current.kind == TokenKind::Symbol && m_current.text == symbol;
            }

            void Advance()
            {
                m_current = m_tokenizer.Next();
            }

            std::string MakeError(std::string_view message) const
            {
                return std::format("Line {}: {}", m_current.line, message);
            }

            std::string MakeUnexpectedTokenError(std::string_view expected) const
            {
                if (m_current.kind == TokenKind::End)
                    return MakeError(std::format("expected {} but the file ended", expected));

                return MakeError(std::format("expected {} but found '{}'", expected, m_current.text));
            }

            std::string_view m_text;
            Tokenizer m_tokenizer;

            // The brushes the first pass stepped over, in the order of the file (see ParseMap).
            std::vector<BrushPlace> m_brushes;

            // The token the parser is looking at; Advance() moves to the next one.
            Token m_current;
        };
    }

    std::expected<MapData, std::string> ParseMap(std::string_view text)
    {
        Parser parser(text);

        return parser.ParseMap();
    }

    std::expected<MapData, std::string> LoadMapFile(const std::filesystem::path& path)
    {
        const std::expected<std::string, std::string> text = Core::ReadTextFile(path);
        if (!text.has_value())
            return std::unexpected(text.error());

        std::expected<MapData, std::string> map = ParseMap(*text);
        if (!map.has_value())
            return std::unexpected(std::format("{}: {}", Core::ToUTF8String(path.filename()), map.error()));

        return map;
    }
}
