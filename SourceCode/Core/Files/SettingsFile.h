#pragma once

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstddef>
#include <expected>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace Abomination::Core
{
    // The values of a settings file (a color grade, the graphics, the player), bound to the variables they are read into
    // and written from. The file is text, one value per line:
    //
    //     # A comment: blank lines and lines starting with # are skipped.
    //     temperature = -0.3
    //     shadows_color = 0.40 0.55 0.50
    //     tone_mapping = AgX
    //     bloom = true
    //
    // A name left out of the file keeps the value its variable already has, so a file needs only what differs from the
    // defaults, and a new setting does not break an old file.
    //
    //     SettingsFile file;
    //     file.Bind("temperature", grade.temperature);   // the variable is remembered by reference:
    //     file.Read(text);                               // Read() changes grade.temperature,
    //     file.Write(oldText);                           // Write() prints its current value.
    //
    // The variables must outlive the SettingsFile.
    class SettingsFile
    {
    public:
        // A number with a point: "0.25", "-3", "1e-3".
        void Bind(std::string_view name, float& value);

        // A whole number: "16".
        void Bind(std::string_view name, int& value);

        // "true" or "false".
        void Bind(std::string_view name, bool& value);

        // Three numbers separated by spaces: a color or a direction.
        void Bind(std::string_view name, glm::vec3& value);

        // Four numbers: a color with its opacity (RGBA).
        void Bind(std::string_view name, glm::vec4& value);

        // Text: the whole value, without the spaces at its ends ("Purgatory", "Maps/Chapel.map").
        void Bind(std::string_view name, std::string& value);

        // Texts separated by commas ("Maps/Chapel.map, Maps/Crypt.map"), each without the spaces at its ends.
        void Bind(std::string_view name, std::vector<std::string>& values);

        // An angle kept in radians, written in degrees, which a person reads more easily: "spread = 4.5" is 4.5 degrees.
        void BindDegrees(std::string_view name, float& radians);

        // One of the names, in the order of the values of the enum (its first name is the value 0): "AgX".
        template <typename Enum, std::size_t Count>
        void Bind(std::string_view name, Enum& value, const std::array<std::string_view, Count>& names)
        {
            BindChoice(
                name, [&value] { return static_cast<std::size_t>(value); },
                [&value](std::size_t index) { value = static_cast<Enum>(index); },
                std::vector<std::string_view>(names.begin(), names.end()));
        }

        // A value of any other kind, by its own text: write gives the text of the value, read sets the value from a text
        // and returns false for a text that is not one.
        void BindText(std::string_view name, std::function<std::string()> write, std::function<bool(std::string_view)> read);

        // A name an older version of the game wrote and this one no longer does: read (an old file is still read past
        // it, see Read), never written again. read sets what replaced it from the text and returns false for a text that
        // is not a value.
        void BindRetired(std::string_view name, std::function<bool(std::string_view)> read);

        // Sets the bound variables from the text of a file. Stops at the first line it cannot read and returns it as
        // "line 4: unknown name "brightness"": the lines above it are already read.
        [[nodiscard]] std::expected<void, std::string> Read(std::string_view text) const;

        // The text of the file with the current values, one line per bound name in the order of binding. The comment at
        // the top of oldText (its first lines that start with #, usually what the file is) is kept above them.
        [[nodiscard]] std::string Write(std::string_view oldText = {}) const;

    private:
        struct Entry
        {
            std::string name;
            // The value as the file holds it, and back; read returns false for text that is not a value of this kind.
            // No write for a retired name (see BindRetired).
            std::function<std::string()> write;
            std::function<bool(std::string_view)> read;
        };

        void BindChoice(std::string_view name, std::function<std::size_t()> get, std::function<void(std::size_t)> set,
                        std::vector<std::string_view> names);

        std::vector<Entry> m_entries;
    };
}
