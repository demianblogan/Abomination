#include "World/MapReflectionProbes.h"

#include "World/MapCoordinates.h"

#include <glm/common.hpp>

#include <sstream>
#include <string>

namespace Abomination::World
{
    std::optional<Renderer::ReflectionProbePlacement> ReadMapReflectionProbe(const MapEntity& entity)
    {
        const std::string* className = FindProperty(entity, "classname");
        if (className == nullptr || *className != ReflectionProbeClassName)
            return std::nullopt;
        const std::string* origin = FindProperty(entity, "origin");
        const std::optional<glm::dvec3> position = origin != nullptr ? ParseVectorProperty(*origin) : std::nullopt;
        if (!position.has_value())
            return std::nullopt;

        Renderer::ReflectionProbePlacement placement{.position = ConvertMapPosition(*position)};
        if (const std::string* box = FindProperty(entity, "box"); box != nullptr)
        {
            std::istringstream stream(*box);
            glm::dvec3 first, second;
            if (stream >> first.x >> first.y >> first.z >> second.x >> second.y >> second.z)
            {
                // The axes of the map turn into those of the game (its y becomes -z), so the corners are sorted again
                // after the conversion.
                const glm::vec3 a = ConvertMapPosition(first);
                const glm::vec3 b = ConvertMapPosition(second);
                placement.boxMinimum = glm::min(a, b);
                placement.boxMaximum = glm::max(a, b);
            }
        }
        return placement;
    }
}
