#pragma once

#include <glm/vec3.hpp>

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace Abomination::Core
{
    class SettingsFile;
}

namespace Abomination::Renderer
{
    // A color grade: how the colors of the finished picture are changed, the way a film is graded to give it its mood
    // (the cold green of purgatory). It works on what the screen shows: colors after the tone mapping, as sRGB numbers
    // 0..1. The neutral grade (all defaults) changes nothing.
    //
    // The GPU does not compute it: the grade is turned into a color table (a 3D LUT, see BuildColorGradeTable) once, and
    // Present only looks every color up in it. So a grade may be as complicated as it likes and still costs one read.
    struct ColorGrade
    {
        // White balance: -1 bluer (colder) .. 1 more orange (warmer); -1 more magenta .. 1 greener.
        float temperature = 0.0f;
        float tint = 0.0f;

        // Contrast around the middle grey: 1 as it is, more pushes the darks and the lights apart.
        float contrast = 1.0f;

        // 0 grey, 1 as it is, more more colorful.
        float saturation = 1.0f;

        // Split toning: the dark parts of the picture are moved towards one color, the light parts towards another
        // (sRGB 0..1; grey 0.5 moves nothing), each by its strength (0 none, 1 the whole difference from grey in black or
        // in white).
        glm::vec3 shadowsColor{0.5f};
        float shadowsStrength = 0.0f;
        glm::vec3 highlightsColor{0.5f};
        float highlightsStrength = 0.0f;

        // Faded blacks, like an old print: the darkest black becomes this grey (0 none).
        float fade = 0.0f;

        bool operator==(const ColorGrade&) const = default;
    };

    // The color table has this many entries along each of red, green and blue: 32 x 32 x 32 colors, read smoothly between
    // them (the change of a grade between two entries is too small to see).
    inline constexpr int ColorGradeTableSize = 32;

    // The grade of one color (sRGB 0..1), the result clamped into 0..1. Needs no OpenGL, so it can be tested.
    [[nodiscard]] glm::vec3 ApplyColorGrade(const ColorGrade& grade, const glm::vec3& color);

    // The color table of a grade: ColorGradeTableSize^3 entries of 4 floats (RGBA, A 1), red changing fastest, then
    // green, then blue; the entry (r, g, b) holds the grade of the color (r, g, b) / (size - 1). For a 3D texture.
    [[nodiscard]] std::vector<float> BuildColorGradeTable(const ColorGrade& grade);

    // Binds the values of a grade to their names in a grade file (Assets/ColorGrades/*.grade, see Core::SettingsFile):
    // "temperature = -0.3", a color as three numbers 0..1 ("shadows_color = 0.40 0.55 0.50"). Saving a grade writes
    // them through it.
    void BindColorGrade(Core::SettingsFile& file, ColorGrade& grade);

    // Reads a grade from the text of a grade file; names left out keep their neutral value. On an unknown name or a
    // number that cannot be read, the line it is on.
    [[nodiscard]] std::expected<ColorGrade, std::string> ParseColorGrade(std::string_view text);
}
