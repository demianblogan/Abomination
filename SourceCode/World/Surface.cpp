#include "World/Surface.h"

#include <array>
#include <utility>

namespace Abomination::World
{
    namespace
    {
        // The starts of the names (after the folder) and their surfaces; the first that fits wins.
        constexpr std::array<std::pair<std::string_view, Surface>, 25> Prefixes{{
            {"Water", Surface::Water},
            {"Puddle_", Surface::Water},
            {"Wood_", Surface::Wood},
            {"Door_", Surface::Wood},
            {"Shutter_", Surface::Wood},
            {"Crate_", Surface::Wood},
            {"Bark_", Surface::Wood},
            {"Tree_", Surface::Wood},
            {"Floor_RottenPlanks", Surface::Wood},
            {"Wall_RottenPlanks", Surface::Wood},
            {"Wall_Logs", Surface::Wood},
            {"Wall_HalfTimber", Surface::Wood},
            {"Roof_Shingles", Surface::Wood},
            {"Metal_", Surface::Metal},
            {"Trim_IronBand", Surface::Metal},
            {"Floor_Mud", Surface::Earth},
            {"Floor_GraveEarth", Surface::Earth},
            {"Floor_DeadGrass", Surface::Earth},
            {"Floor_Straw", Surface::Earth},
            {"Floor_AshEmbers", Surface::Earth},
            {"Roof_Thatch", Surface::Earth},
            {"Wall_Daub", Surface::Earth},
            {"Grass_", Surface::Earth},
            {"Leaves_", Surface::Earth},
            {"Cloth_", Surface::Cloth},
        }};
    }

    Surface FindSurfaceOfTexture(std::string_view textureName)
    {
        // The name without its folder: "Episode1/Wood_Charred" -> "Wood_Charred".
        if (const std::size_t slash = textureName.rfind('/'); slash != std::string_view::npos)
            textureName.remove_prefix(slash + 1);

        for (const auto& [prefix, surface] : Prefixes)
            if (textureName.starts_with(prefix))
                return surface;
        return Surface::Stone;
    }
}
