#include "Baking/LightProbes.h"

#include "World/MapCoordinates.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace Abomination::Baking
{
    LightProbeGrid PlaceLightProbes(const World::LightmapAtlas& atlas, float spacing)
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
