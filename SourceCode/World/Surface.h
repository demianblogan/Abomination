#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

// What a surface of the level is made of, from the name of its texture: what flies off it when the axe hits it (and,
// later, how steps and hits on it sound).
namespace Abomination::World
{
    enum class Surface : std::uint8_t
    {
        Stone,
        Metal,
        Wood,
        Earth,
        Cloth,
        Water,

        // A dead body (sewn into a sack): it bleeds.
        Body,
    };

    // How many surfaces there are (for arrays with one value per surface).
    inline constexpr std::size_t SurfaceCount = static_cast<std::size_t>(Surface::Body) + 1;

    // The surface of a texture of the map ("Episode1/Wood_Charred"), by the start of its name in the folder: Wood_, Metal_,
    // Floor_Mud, ... Anything not listed is stone, as most of the level is.
    [[nodiscard]] Surface FindSurfaceOfTexture(std::string_view textureName);
}
