#pragma once

#include "Core/Scene/Transform.h"
#include "Renderer/Fog.h"
#include "Renderer/Light.h"
#include "World/MapData.h"

#include <optional>

// The lights of a map: the point entities point_light and spot_light (Tools/TrenchBroom/Abomination/Abomination.fgd),
// named like the lights of Unity.
//
// Their properties, in the units of the map:
//   intensity  the light at 1 m (3 lights a white wall fully, like the sun); 5 by default, 30 for a spot
//   range      where the light is faded out, in units (320 = 10 m)
//   _color     the color as TrenchBroom picks it, "R G B" from 0 to 255 (sRGB)
// and of a spot only:
//   angles     where it shines, "pitch yaw roll" in degrees, as the rotate tool of TrenchBroom writes them: yaw around
//              the vertical like the angle of other entities (0 along +X of the map), pitch from 90 (straight down) to
//              -90 (straight up); roll does nothing to a round cone. Without it the spot shines along +X, as
//              TrenchBroom shows an entity without angles.
//   cone       the angle from the axis to the edge of the light, in degrees
//   inner_cone the angle up to which the light is full, in degrees (it fades out between inner_cone and cone)
namespace Abomination::World
{
    // A light as the level places it: where it is, where it points and what it gives.
    struct MapLight
    {
        Core::Transform transform;
        Renderer::Light light;
    };

    // The light of a point_light or spot_light entity, or nothing for any other entity. A missing or unreadable property
    // keeps its default (see Renderer::Light).
    [[nodiscard]] std::optional<MapLight> ReadMapLight(const MapEntity& entity);

    // Reads intensity, range and _color of any entity that gives light (a light, a torch) into light; a property the
    // entity does not have keeps the value light has.
    void ReadLightProperties(const MapEntity& entity, Renderer::Light& light);

    // The sun of the map, from the properties of its world (worldspawn), each with a default:
    //   sun_angles     where the sunlight shines, "pitch yaw roll" like the angles of a spot (pitch 90 straight down)
    //   sun_color      "R G B" from 0 to 255 (sRGB)
    //   sun_intensity  the light on a surface facing the sun
    //   sky_color      "R G B" of the light of the sky, from 0 to 255 (sRGB)
    //   sky_intensity  the light of the whole sky on an open floor
    [[nodiscard]] Renderer::Sun ReadMapSun(const MapEntity& world);

    // Towards the sun whose light shines along sun_angles pitch and yaw (degrees, as in the map): what ReadMapSun puts
    // into Renderer::Sun::towardsSun, and the Lighting window when the sun is moved there.
    [[nodiscard]] glm::vec3 CalculateSunDirection(float pitchDegrees, float yawDegrees);

    // The fog of the map, from the properties of its world, each with a default (see Renderer::Fog):
    //   fog_color     "R G B" from 0 to 255 (sRGB)
    //   fog_distance  how far (units) half of a surface is still seen through the fog at the ground; 0: no fog
    //   fog_height    how much higher (units) the fog is half as dense
    //   fog_base      the height (units, map Z) of the ground where the fog is densest
    [[nodiscard]] Renderer::Fog ReadMapFog(const MapEntity& world);
}
