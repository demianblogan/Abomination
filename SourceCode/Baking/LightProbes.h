#pragma once

#include "World/LightmapAtlas.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <functional>
#include <optional>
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

    // A grid of probes (all of them still dark) every spacing meters over the box around all the faces of atlas; with area
    // (x0, y0, x1, y1 in map units) only over the part of that box above it, from the lowest face to the highest.
    //
    // A level has two grids (see BakeResult): a fine one, a probe every meter, over the area where the fights are (the
    // island, the bridge, the square), and a coarse one over the whole level. One fine grid over the whole town was
    // millions of probes in the air over the roofs: 600 MB of file and of video memory.
    [[nodiscard]] LightProbeGrid PlaceLightProbes(const World::LightmapAtlas& atlas, float spacing,
                                                  const std::optional<glm::dvec4>& area = std::nullopt);

    // Where probe index of grid stands (meters).
    [[nodiscard]] glm::vec3 CalculateProbePosition(const LightProbeGrid& grid, std::size_t index);

    // The light from everywhere that probe gives a surface facing normal (length 1): see LightProbe. The sun not included.
    [[nodiscard]] glm::vec3 CalculateProbeLight(const LightProbe& probe, const glm::vec3& normal);

    // How brightly fog is lit at probe: haze scatters the light from every direction alike, so it is the average of the
    // light all around (a of every color) and a quarter of the light of the sun as much as the probe sees it (the sun
    // shines on one side of the sphere of directions; spread over all of them it gives a quarter, the same units as a).
    // sunLight is the color of the sun times its intensity. Lit.frag reads it from a texture (see LightProbeVolume::fog).
    [[nodiscard]] glm::vec3 CalculateProbeFogLight(const LightProbe& probe, const glm::vec3& sunLight);

    // How brightly fog is lit in the open air of the level: the middle value (the median, of every color apart) of the
    // fog light of the probes that see the sun (of all of them if none does). The fog color of the map is the color
    // there; the shader makes fog darker where its light is less than this (in the hall) and brighter where it is more.
    // The median, not the average: a few probes beside a bright wall or deep in the ground do not move it.
    [[nodiscard]] glm::vec3 CalculateOpenAirFogLight(const LightProbeGrid& grid, const glm::vec3& sunLight);

    // Smooths a value of every probe of a grid of size (x fastest, then y, then z, as LightProbeGrid::probes) in place:
    // weights 1 2 1 along each axis, the edge repeated beyond the edges. For the light of the fog: whether a probe sees
    // the sun is nearly yes or no, and with a probe every meter the sun through the windows of the chapel lit boxes of
    // haze, a meter wide, which a brighter exposure showed. Blurred over the neighbours, a shaft of sun becomes a soft
    // glow along its way. (Sharp shafts need the shadow of the sun at every point of the fog: the shadows branch.)
    void BlurProbeValues(std::vector<glm::vec3>& values, const glm::ivec3& size);

    // How much of the sun every probe of grid sees under the open sky (0..1, one value per probe): its sunVisibility, but 0
    // under a roof. For the fog without the light shafts: it keeps the light of the sun outside, and no cloud of it stands
    // behind the windows of a building. isRoofBetween(position, position above) says whether a probe has a roof between
    // itself and the probe above it; what is over the grid counts as sky. A probe under something small, a cross or the
    // rail of a fence (fewer than 4 probes of the 3 x 3 around it at its height are covered), is still under the open sky:
    // else it would be a dark spot in the haze. Runs on all cores: isRoofBetween is called from several threads at once.
    [[nodiscard]] std::vector<float> CalculateOpenSun(
        const LightProbeGrid& grid, const std::function<bool(const glm::vec3&, const glm::vec3&)>& isRoofBetween);

    // Keeps a value of the probes of grid (one per probe, in the order of LightProbeGrid::probes) from shining through
    // walls: of two neighbouring probes (in the 3 x 3 x 3 around a probe, the corners of a cell the shader blends) with a
    // wall between them (isBlocked(position, position)), the brighter takes the darker value, if it is more than 1.5
    // times brighter (luminance). For the light of the fog: the shader blends the probes of a cell whatever stands
    // between them, and with a probe every meter the fog by the inner side of a wall of the chapel took the light of the
    // sunny courtyard behind it (or of a probe in the wall, which has the average of both sides): smoke along every wall,
    // thickest in the corners. Dark wins because fog 20 times too bright in a dark hall is seen at once, while fog a little
    // darker for a meter outside a wall is not. Two probes in the open air of one room keep their values (a shaft of sun).
    // Runs on all cores: isBlocked is called from several threads at once.
    void SealProbeValuesAcrossWalls(std::vector<glm::vec3>& values, const LightProbeGrid& grid,
                                    const std::function<bool(const glm::vec3&, const glm::vec3&)>& isBlocked);
}
