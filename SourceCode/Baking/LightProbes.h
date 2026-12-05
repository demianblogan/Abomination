#pragma once

#include "World/LightmapAtlas.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <vector>

// Light probes: the baked light for everything that has no lightmap (the models, the monsters, the weapon in the hands).
// A probe is a point in the air of the level that remembers how much light comes to it from every direction; a grid of
// them fills the whole level, and a model takes the light of the probes around it (see Lit.frag). So a dog in the dark
// hall is dark, and in the courtyard it is lit by the sky and the sun.
namespace Abomination::Baking
{
    // The light that one probe remembers.
    //
    // The light from everywhere on a surface facing a direction n (length 1), in the units of the lightmap (what a
    // surface gets, as the luxels hold it), is max(0, a + dot(b, n)) for every color: a is the light from all around,
    // b the direction it comes from more (with its strength). Like a lamp shade that is brighter on one side. It is the
    // first two bands of spherical harmonics, which is what such a light looks like from far away: smooth, no details.
    // red, green and blue hold (a, b.x, b.y, b.z) of their color.
    //
    // The sun is apart (sunVisibility, 0..1: how much of it the probe sees): it is one sharp direction, which the smooth
    // form above would smear over half the sphere. The shader lights a model by the sun as by a lamp, times this.
    struct LightProbe
    {
        glm::vec4 red{0.0f};
        glm::vec4 green{0.0f};
        glm::vec4 blue{0.0f};
        float sunVisibility = 0.0f;
    };

    // Probes standing in a regular grid over the whole level: probe (x, y, z) is at origin + (x, y, z) * spacing, in game
    // coordinates (meters). The probes are stored with x changing fastest, then y, then z, as a 3D texture takes them.
    struct LightProbeGrid
    {
        glm::vec3 origin{0.0f};
        float spacing = 1.0f;
        glm::ivec3 size{0};
        std::vector<LightProbe> probes;
    };

    // A grid of probes (all of them still dark) every spacing meters over the box around all the faces of atlas.
    [[nodiscard]] LightProbeGrid PlaceLightProbes(const World::LightmapAtlas& atlas, float spacing);

    // Where probe index of grid stands (meters).
    [[nodiscard]] glm::vec3 CalculateProbePosition(const LightProbeGrid& grid, std::size_t index);

    // The light from everywhere that probe gives a surface facing normal (length 1): see LightProbe. The sun not included.
    [[nodiscard]] glm::vec3 CalculateProbeLight(const LightProbe& probe, const glm::vec3& normal);
}
