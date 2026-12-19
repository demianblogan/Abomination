#include "Core/Files/SettingsFile.h"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <charconv>
#include <format>
#include <utility>

namespace Abomination::Core
{
    namespace
    {
        // The end of a line in the files written: CRLF, like every text file of the repository on Windows.
        constexpr std::string_view LineEnd = "\r\n";

        std::string_view Trim(std::string_view text)
        {
            constexpr std::string_view Spaces = " \t\r";
            const std::size_t first = text.find_first_not_of(Spaces);
            if (first == std::string_view::npos)
                return {};
            return text.substr(first, text.find_last_not_of(Spaces) - first + 1);
        }

        // Reads count numbers separated by spaces from text; false unless the text is exactly that many numbers.
        // from_chars reads one number from the start of a range and returns where it stopped: it uses no locale, so a
        // point is always the decimal point, whatever language Windows is set to.
        template <typename Number>
        bool ReadNumbers(std::string_view text, Number* values, int count)
        {
            const char* position = text.data();
            const char* const end = text.data() + text.size();
            for (int index = 0; index < count; ++index)
            {
                while (position != end && (*position == ' ' || *position == '\t'))
                    ++position;
                const auto [next, error] = std::from_chars(position, end, values[index]);
                if (error != std::errc())
                    return false;
                position = next;
            }
            return Trim(std::string_view(position, end)).empty();
        }
    }

    void SettingsFile::Bind(std::string_view name, float& value)
    {
        // "{}" prints the shortest text that reads back as the same float: 0.1f as "0.1", not "0.100000001".
        m_entries.push_back({std::string(name), [&value] { return std::format("{}", value); },
                             [&value](std::string_view text) { return ReadNumbers(text, &value, 1); }});
    }

    void SettingsFile::Bind(std::string_view name, int& value)
    {
        m_entries.push_back({std::string(name), [&value] { return std::format("{}", value); },
                             [&value](std::string_view text) { return ReadNumbers(text, &value, 1); }});
    }

    void SettingsFile::Bind(std::string_view name, bool& value)
    {
        m_entries.push_back({std::string(name), [&value] { return std::string(value ? "true" : "false"); },
                             [&value](std::string_view text)
                             {
                                 if (text != "true" && text != "false")
                                     return false;
                                 value = text == "true";
                                 return true;
                             }});
    }

    void SettingsFile::Bind(std::string_view name, glm::vec3& value)
    {
        m_entries.push_back({std::string(name), [&value] { return std::format("{} {} {}", value.x, value.y, value.z); },
                             [&value](std::string_view text) { return ReadNumbers(text, &value.x, 3); }});
    }

    void SettingsFile::Bind(std::string_view name, glm::vec4& value)
    {
        m_entries.push_back({std::string(name),
                             [&value] { return std::format("{} {} {} {}", value.x, value.y, value.z, value.w); },
                             [&value](std::string_view text) { return ReadNumbers(text, &value.x, 4); }});
    }

    void SettingsFile::BindText(std::string_view name, std::function<std::string()> write,
                                std::function<bool(std::string_view)> read)
    {
        m_entries.push_back({std::string(name), std::move(write), std::move(read)});
    }

    void SettingsFile::BindRetired(std::string_view name, std::function<bool(std::string_view)> read)
    {
        m_entries.push_back({std::string(name), nullptr, std::move(read)});
    }

    void SettingsFile::Bind(std::string_view name, std::string& value)
    {
        m_entries.push_back({std::string(name), [&value] { return value; },
                             [&value](std::string_view text)
                             {
                                 value = text;
                                 return true;
                             }});
    }

    void SettingsFile::Bind(std::string_view name, std::vector<std::string>& values)
    {
        m_entries.push_back({std::string(name),
                             [&values]
                             {
                                 std::string text;
                                 for (const std::string& value : values)
                                     text += (text.empty() ? "" : ", ") + value;
                                 return text;
                             },
                             [&values](std::string_view text)
                             {
                                 values.clear();
                                 while (!text.empty())
                                 {
                                     const std::size_t comma = text.find(',');
                                     const std::string_view item = Trim(text.substr(0, comma));
                                     if (!item.empty())
                                         values.emplace_back(item);
                                     text = comma == std::string_view::npos ? std::string_view() : text.substr(comma + 1);
                                 }
                                 return true;
                             }});
    }

    void SettingsFile::BindDegrees(std::string_view name, float& radians)
    {
        // Converted with glm, like the degree sliders of the overlay (a saved angle may come back a last digit off).
        m_entries.push_back({std::string(name), [&radians] { return std::format("{}", glm::degrees(radians)); },
                             [&radians](std::string_view text)
                             {
                                 float degrees = 0.0f;
                                 if (!ReadNumbers(text, &degrees, 1))
                                     return false;
                                 radians = glm::radians(degrees);
                                 return true;
                             }});
    }

    void SettingsFile::BindChoice(std::string_view name, std::function<std::size_t()> get,
                                  std::function<void(std::size_t)> set, std::vector<std::string_view> names)
    {
        m_entries.push_back({std::string(name), [get, names] { return std::string(names[get()]); },
                             [set, names](std::string_view text)
                             {
                                 for (std::size_t index = 0; index < names.size(); ++index)
                                     if (names[index] == text)
                                     {
                                         set(index);
                                         return true;
                                     }
                                 return false;
                             }});
    }

    std::expected<void, std::string> SettingsFile::Read(std::string_view text) const
    {
        int lineNumber = 0;
        while (!text.empty())
        {
            const std::size_t lineEnd = text.find('\n');
            const std::string_view line = Trim(text.substr(0, lineEnd));
            text = lineEnd == std::string_view::npos ? std::string_view() : text.substr(lineEnd + 1);
            ++lineNumber;
            if (line.empty() || line.front() == '#')
                continue;

            const std::size_t equals = line.find('=');
            if (equals == std::string_view::npos)
                return std::unexpected(std::format("line {}: no '=' in \"{}\"", lineNumber, line));
            const std::string_view name = Trim(line.substr(0, equals));
            const std::string_view value = Trim(line.substr(equals + 1));

            const auto entry = std::ranges::find(m_entries, name, &Entry::name);
            if (entry == m_entries.end())
                return std::unexpected(std::format("line {}: unknown name \"{}\"", lineNumber, name));
            if (!entry->read(value))
                return std::unexpected(std::format("line {}: \"{}\" cannot be \"{}\"", lineNumber, name, value));
        }
        return {};
    }

    std::string SettingsFile::Write(std::string_view oldText) const
    {
        std::string text;

        // The comment at the top of the old file, line by line, until the first line that is not a comment.
        while (!oldText.empty())
        {
            const std::size_t lineEnd = oldText.find('\n');
            const std::string_view line = Trim(oldText.substr(0, lineEnd));
            if (line.empty() || line.front() != '#')
                break;
            text += line;
            text += LineEnd;
            oldText = lineEnd == std::string_view::npos ? std::string_view() : oldText.substr(lineEnd + 1);
        }

        for (const Entry& entry : m_entries)
            if (entry.write)
                text += std::format("{} = {}{}", entry.name, entry.write(), LineEnd);
        return text;
    }
}
