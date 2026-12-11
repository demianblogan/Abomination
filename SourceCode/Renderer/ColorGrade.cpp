#include "Renderer/ColorGrade.h"

#include "Core/Files/SettingsFile.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cstddef>

namespace Abomination::Renderer
{
    namespace
    {
        // The brightness of a color as the eye sees it (Rec. 709 weights: green counts most).
        float CalculateLuminance(const glm::vec3& color)
        {
            return glm::dot(color, glm::vec3(0.2126f, 0.7152f, 0.0722f));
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

    void BindColorGrade(Core::SettingsFile& file, ColorGrade& grade)
    {
        file.Bind("temperature", grade.temperature);
        file.Bind("tint", grade.tint);
        file.Bind("contrast", grade.contrast);
        file.Bind("saturation", grade.saturation);
        file.Bind("shadows_color", grade.shadowsColor);
        file.Bind("shadows_strength", grade.shadowsStrength);
        file.Bind("highlights_color", grade.highlightsColor);
        file.Bind("highlights_strength", grade.highlightsStrength);
        file.Bind("fade", grade.fade);
    }

    std::expected<ColorGrade, std::string> ParseColorGrade(std::string_view text)
    {
        ColorGrade grade;
        Core::SettingsFile file;
        BindColorGrade(file, grade);
        if (const std::expected<void, std::string> read = file.Read(text); !read.has_value())
            return std::unexpected(read.error());
        return grade;
    }
}
