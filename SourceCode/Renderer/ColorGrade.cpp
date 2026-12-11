#include "Renderer/ColorGrade.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <charconv>
#include <cstddef>
#include <format>

namespace Abomination::Renderer
{
    namespace
    {
        // The brightness of a color as the eye sees it (Rec. 709 weights: green counts most).
        float CalculateLuminance(const glm::vec3& color)
        {
            return glm::dot(color, glm::vec3(0.2126f, 0.7152f, 0.0722f));
        }

        // The text without the spaces and tabs at its ends.
        std::string_view Trim(std::string_view text)
        {
            const std::size_t first = text.find_first_not_of(" \t\r");
            if (first == std::string_view::npos)
                return {};
            const std::size_t last = text.find_last_not_of(" \t\r");
            return text.substr(first, last - first + 1);
        }

        // Reads count numbers apart by spaces into values; false if there are not exactly so many.
        bool ReadNumbers(std::string_view text, float* values, int count)
        {
            const char* position = text.data();
            const char* end = text.data() + text.size();
            for (int index = 0; index < count; ++index)
            {
                while (position < end && (*position == ' ' || *position == '\t'))
                    ++position;
                const auto [next, error] = std::from_chars(position, end, values[index]);
                if (error != std::errc())
                    return false;
                position = next;
            }
            while (position < end && (*position == ' ' || *position == '\t'))
                ++position;
            return position == end;
        }
    }

    glm::vec3 ApplyColorGrade(const ColorGrade& grade, const glm::vec3& color)
    {
        glm::vec3 result = color;

        // White balance: warmer is more red and less blue, greener is more green and less of the other two (magenta).
        result *= glm::vec3(1.0f + 0.1f * grade.temperature, 1.0f, 1.0f - 0.1f * grade.temperature);
        result *= glm::vec3(1.0f - 0.05f * grade.tint, 1.0f + 0.1f * grade.tint, 1.0f - 0.05f * grade.tint);

        // Contrast: the distance from the middle grey (0.5 of the screen) times the contrast.
        result = (result - 0.5f) * grade.contrast + 0.5f;

        // Saturation: the distance from the grey of the same brightness times the saturation.
        float luminance = CalculateLuminance(result);
        result = luminance + (result - luminance) * grade.saturation;

        // Split toning: the darks get their color by how dark they are, the lights theirs by how light, both falling off
        // smoothly (squared) towards the other end, so the middle tones change least.
        luminance = glm::clamp(CalculateLuminance(result), 0.0f, 1.0f);
        const float darkness = (1.0f - luminance) * (1.0f - luminance);
        const float lightness = luminance * luminance;
        result += (grade.shadowsColor - 0.5f) * grade.shadowsStrength * darkness;
        result += (grade.highlightsColor - 0.5f) * grade.highlightsStrength * lightness;

        // Fade: 0..1 becomes fade..1.
        result = grade.fade + result * (1.0f - grade.fade);

        return glm::clamp(result, 0.0f, 1.0f);
    }

    std::vector<float> BuildColorGradeTable(const ColorGrade& grade)
    {
        constexpr int Size = ColorGradeTableSize;
        std::vector<float> table;
        table.reserve(static_cast<std::size_t>(Size * Size * Size * 4));
        for (int blue = 0; blue < Size; ++blue)
            for (int green = 0; green < Size; ++green)
                for (int red = 0; red < Size; ++red)
                {
                    const glm::vec3 color = glm::vec3(red, green, blue) / static_cast<float>(Size - 1);
                    const glm::vec3 graded = ApplyColorGrade(grade, color);
                    table.insert(table.end(), {graded.r, graded.g, graded.b, 1.0f});
                }
        return table;
    }

    std::expected<ColorGrade, std::string> ParseColorGrade(std::string_view text)
    {
        ColorGrade grade;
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

            // Every name and where its value goes: one number or a color of three.
            struct Field
            {
                std::string_view name;
                float* values;
                int count;
            };
            const Field fields[] = {
                {"temperature", &grade.temperature, 1},
                {"tint", &grade.tint, 1},
                {"contrast", &grade.contrast, 1},
                {"saturation", &grade.saturation, 1},
                {"shadows_color", &grade.shadowsColor.x, 3},
                {"shadows_strength", &grade.shadowsStrength, 1},
                {"highlights_color", &grade.highlightsColor.x, 3},
                {"highlights_strength", &grade.highlightsStrength, 1},
                {"fade", &grade.fade, 1},
            };
            bool isKnown = false;
            for (const Field& field : fields)
                if (field.name == name)
                {
                    if (!ReadNumbers(value, field.values, field.count))
                        return std::unexpected(std::format("line {}: \"{}\" needs {} number(s), not \"{}\"", lineNumber,
                                                           name, field.count, value));
                    isKnown = true;
                }
            if (!isKnown)
                return std::unexpected(std::format("line {}: unknown name \"{}\"", lineNumber, name));
        }
        return grade;
    }
}
