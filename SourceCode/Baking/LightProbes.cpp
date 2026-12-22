#include "Baking/LightProbes.h"

#include "Core/Threading/ParallelFor.h"
#include "World/MapCoordinates.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace Abomination::Baking
{
    LightProbeGrid PlaceLightProbes(const World::LightmapAtlas& atlas, float spacing, const std::optional<glm::dvec4>& area)
    {
        LightProbeGrid grid{.spacing = spacing};
        if (atlas.faces.empty() || spacing <= 0.0f)
            return grid;

        // The box around every corner of every face, in game coordinates.
        glm::vec3 lowest(std::numeric_limits<float>::max());
        glm::vec3 highest(std::numeric_limits<float>::lowest());
        for (const World::LightmapFace& face : atlas.faces)
            for (const glm::dvec3& corner : face.polygon)
            {
                const glm::vec3 position = World::ConvertMapPosition(corner);
                lowest = glm::min(lowest, position);
                highest = glm::max(highest, position);
            }

        // Only above the area: its corners in game coordinates (map x is game x, map y is game -z), the height kept.
        if (area.has_value())
        {
            const glm::vec3 a = World::ConvertMapPosition({area->x, area->y, 0.0});
            const glm::vec3 b = World::ConvertMapPosition({area->z, area->w, 0.0});
            lowest.x = std::max(lowest.x, std::min(a.x, b.x));
            highest.x = std::min(highest.x, std::max(a.x, b.x));
            lowest.z = std::max(lowest.z, std::min(a.z, b.z));
            highest.z = std::min(highest.z, std::max(a.z, b.z));
            if (lowest.x > highest.x || lowest.z > highest.z)
                return grid;
        }

        // Enough probes to reach the far side of the box (a probe on each side of it), the grid centered on the box.
        const glm::vec3 extent = highest - lowest;
        grid.size = glm::ivec3(glm::ceil(extent / spacing)) + 1;
        grid.origin = (lowest + highest) * 0.5f - glm::vec3(grid.size - 1) * spacing * 0.5f;
        grid.probes.resize(static_cast<std::size_t>(grid.size.x) * static_cast<std::size_t>(grid.size.y) *
                           static_cast<std::size_t>(grid.size.z));
        return grid;
    }

    glm::vec3 CalculateProbePosition(const LightProbeGrid& grid, std::size_t index)
    {
        const std::size_t width = static_cast<std::size_t>(grid.size.x);
        const std::size_t layer = width * static_cast<std::size_t>(grid.size.y);
        const glm::vec3 cell(static_cast<float>(index % width), static_cast<float>(index % layer / width),
                             static_cast<float>(index / layer));
        return grid.origin + cell * grid.spacing;
    }

    glm::vec3 CalculateProbeLight(const LightProbe& probe, const glm::vec3& normal)
    {
        const auto one = [&normal](const glm::vec4& color)
        {
            return std::max(0.0f, color.x + glm::dot(glm::vec3(color.y, color.z, color.w), normal));
        };
        return glm::vec3(one(probe.red), one(probe.green), one(probe.blue));
    }
    glm::vec3 CalculateProbeFogLight(const LightProbe& probe, const glm::vec3& sunLight)
    {
        return glm::vec3(probe.red.x, probe.green.x, probe.blue.x) + sunLight * (0.25f * probe.sunVisibility);
    }

    void BlurProbeValues(std::vector<glm::vec3>& values, const glm::ivec3& size)
    {
        // Separable: along x, then y, then z (the same as the 3 x 3 x 3 weights, the product of 1 2 1 along each axis).
        const auto index = [&size](int x, int y, int z)
        {
            return (static_cast<std::size_t>(z) * size.y + y) * size.x + x;
        };
        std::vector<glm::vec3> pass(values.size());
        for (int axis = 0; axis < 3; ++axis)
        {
            for (int z = 0; z < size.z; ++z)
                for (int y = 0; y < size.y; ++y)
                    for (int x = 0; x < size.x; ++x)
                    {
                        const glm::ivec3 here(x, y, z);
                        glm::ivec3 before = here, after = here;
                        before[axis] = std::max(here[axis] - 1, 0);
                        after[axis] = std::min(here[axis] + 1, size[axis] - 1);
                        pass[index(x, y, z)] = 0.25f * values[index(before.x, before.y, before.z)] +
                                               0.5f * values[index(x, y, z)] +
                                               0.25f * values[index(after.x, after.y, after.z)];
                    }
            values.swap(pass);
        }
    }

    std::vector<float> CalculateOpenSun(const LightProbeGrid& grid,
                                        const std::function<bool(const glm::vec3&, const glm::vec3&)>& isRoofBetween)
    {
        const glm::ivec3 size = grid.size;
        const auto index = [&size](int x, int y, int z)
        {
            return (static_cast<std::size_t>(z) * size.y + y) * size.x + x;
        };

        // Every column from its top down: below a roof all the probes are covered, so no more lines are traced there. Bytes,
        // not vector<bool>: its bits share bytes, which the cores would overwrite for each other.
        std::vector<std::uint8_t> isCovered(grid.probes.size(), 0);
        Core::ParallelFor(static_cast<std::size_t>(size.z), 1, [&](std::size_t layer)
        {
            const int z = static_cast<int>(layer);
            for (int x = 0; x < size.x; ++x)
                for (int y = size.y - 2; y >= 0; --y)
                {
                    const std::size_t here = index(x, y, z);
                    const std::size_t above = index(x, y + 1, z);
                    isCovered[here] = isCovered[above] != 0 ||
                                              isRoofBetween(CalculateProbePosition(grid, here),
                                                            CalculateProbePosition(grid, above))
                                          ? 1
                                          : 0;
                }
        });

        // A roof covers at least the corner of a room: 4 of the 9 probes around. Beyond the edge the edge is repeated.
        constexpr int MinimumCovered = 4;
        std::vector<float> openSun(grid.probes.size(), 0.0f);
        Core::ParallelFor(static_cast<std::size_t>(size.z), 1, [&](std::size_t layer)
        {
            const int z = static_cast<int>(layer);
            for (int y = 0; y < size.y; ++y)
                for (int x = 0; x < size.x; ++x)
                {
                    const std::size_t here = index(x, y, z);
                    int coveredCount = 0;
                    if (isCovered[here] != 0)
                        for (int dz = -1; dz <= 1; ++dz)
                            for (int dx = -1; dx <= 1; ++dx)
                                coveredCount += isCovered[index(std::clamp(x + dx, 0, size.x - 1), y,
                                                                std::clamp(z + dz, 0, size.z - 1))];
                    if (coveredCount < MinimumCovered)
                        openSun[here] = grid.probes[here].sunVisibility;
                }
        });
        return openSun;
    }

    void SealProbeValuesAcrossWalls(std::vector<glm::vec3>& values, const LightProbeGrid& grid,
                                    const std::function<bool(const glm::vec3&, const glm::vec3&)>& isBlocked)
    {
        // A pair counts when one is this many times brighter than the other: a wall between two probes of nearly the same
        // light changes nothing, and most pairs are such, so fewer rays are traced.
        constexpr float MinimumContrast = 1.5f;
        const auto luminance = [](const glm::vec3& color)
        {
            return glm::dot(color, glm::vec3(0.2126f, 0.7152f, 0.0722f));
        };
        const glm::ivec3 size = grid.size;
        const auto index = [&size](const glm::ivec3& cell)
        {
            return (static_cast<std::size_t>(cell.z) * size.y + cell.y) * size.x + cell.x;
        };

        // Every probe looks at its 26 neighbours that are darker by the contrast and takes the darkest of them it has a
        // wall to. Only the brighter probe of a pair changes, so a pair is traced once, from its brighter side, and every
        // probe writes only itself: the layers of the grid are shared among all cores. Read from the values as they came,
        // so a dark value moves one probe only (from a room into its wall or through it to the probe beyond), not on and
        // on into the open air.
        const std::vector<glm::vec3> original = values;
        const auto sealLayer = [&](int z)
        {
            for (int y = 0; y < size.y; ++y)
                for (int x = 0; x < size.x; ++x)
                {
                    const glm::ivec3 here(x, y, z);
                    const std::size_t a = index(here);
                    const float light = luminance(original[a]);
                    for (int dz = -1; dz <= 1; ++dz)
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx)
                            {
                                const glm::ivec3 there = here + glm::ivec3(dx, dy, dz);
                                if (there == here || glm::any(glm::lessThan(there, glm::ivec3(0))) ||
                                    glm::any(glm::greaterThanEqual(there, size)))
                                    continue;
                                const std::size_t b = index(there);
                                if (light <= MinimumContrast * luminance(original[b]))
                                    continue;
                                if (isBlocked(CalculateProbePosition(grid, a), CalculateProbePosition(grid, b)))
                                    values[a] = glm::min(values[a], original[b]);
                            }
                }
        };
        Core::ParallelFor(static_cast<std::size_t>(size.z), 1, [&](std::size_t z) { sealLayer(static_cast<int>(z)); });
    }

    glm::vec3 CalculateOpenAirFogLight(const LightProbeGrid& grid, const glm::vec3& sunLight)
    {
        const bool anySeesSun = std::ranges::any_of(grid.probes, [](const LightProbe& probe)
        {
            return probe.sunVisibility > 0.5f;
        });
        std::vector<float> colors[3];
        for (const LightProbe& probe : grid.probes)
        {
            if (anySeesSun && probe.sunVisibility <= 0.5f)
                continue;
            const glm::vec3 light = CalculateProbeFogLight(probe, sunLight);
            for (int color = 0; color < 3; ++color)
                colors[color].push_back(light[color]);
        }

        // nth_element puts the middle value where it would be if all were sorted, without sorting the rest.
        glm::vec3 median(0.0f);
        for (int color = 0; color < 3; ++color)
        {
            std::vector<float>& values = colors[color];
            if (values.empty())
                continue;
            const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
            std::ranges::nth_element(values, middle);
            median[color] = *middle;
        }
        return median;
    }
}
