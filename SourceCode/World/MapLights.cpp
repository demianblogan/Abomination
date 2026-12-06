#include "World/MapLights.h"

#include "Core/Math/Units.h"
#include "Renderer/ColorSpace.h"
#include "World/MapCoordinates.h"

#include <glm/common.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <numbers>
#include <string>

namespace Abomination::World
{
    namespace
    {
        // A spot is stronger by default than a point light: it lights a patch far from itself (across a room), where the
        // light of 5 at 1 m is long gone (1/25 of it at 5 m); a point light usually stands by the wall it lights.
        constexpr float DefaultSpotIntensity = 30.0f;

        // A spot points along its local forward (-Z), turned first up or down by the pitch around its right side, then
        // around the vertical by the yaw, like the camera (see Core::Transform). The angles are "pitch yaw roll" as
        // TrenchBroom writes them, with a positive pitch down; the camera turns up by a positive pitch, so it is negated.
        // Without angles, all of them are 0: along +X of the map.
        glm::quat CalculateAnglesRotation(const glm::dvec3& angles)
        {
            const float pitch = -glm::radians(static_cast<float>(angles.x));
            const float yaw = ConvertMapAngleToYaw(angles.y);

            return glm::angleAxis(yaw, Core::WorldUp) * glm::angleAxis(pitch, Core::LocalRight);
        }

        glm::quat ReadSpotRotation(const MapEntity& entity)
        {
            glm::dvec3 angles(0.0);
            if (const std::string* text = FindProperty(entity, "angles"); text != nullptr)
                angles = ParseVectorProperty(*text).value_or(angles);

            return CalculateAnglesRotation(angles);
        }

        // The sun of a map that does not set it: from 50 degrees above the horizon, a little warm.
        constexpr glm::dvec3 DefaultSunAngles(50.0, 30.0, 0.0);
        constexpr glm::vec3 DefaultSunColor(255.0f, 228.0f, 190.0f);

        // The sky without a sun_color of its own: a cold gray blue, against the warm sun.
        constexpr glm::vec3 DefaultSkyColor(150.0f, 165.0f, 190.0f);

        // The fog of a map that does not set it: the sickly green haze of Episode 1, half gone at 40 m on the ground,
        // half as dense every 8 m higher.
        constexpr glm::vec3 DefaultFogColor(107.0f, 115.0f, 92.0f);
        constexpr double DefaultFogDistance = 1280.0;
        constexpr double DefaultFogHeight = 256.0;
    }

    void ReadLightProperties(const MapEntity& entity, Renderer::Light& light)
    {
        light.intensity = static_cast<float>(ReadNumberProperty(entity, "intensity", light.intensity));
        light.range = static_cast<float>(
            Core::MapUnitsToMeters(ReadNumberProperty(entity, "range", Core::MetersToMapUnits(double{light.range}))));

        // TrenchBroom writes a color as three numbers from 0 to 255, picked on the screen, so in sRGB.
        if (const std::string* colorText = FindProperty(entity, "_color"); colorText != nullptr)
            if (const std::optional<glm::dvec3> color = ParseVectorProperty(*colorText); color.has_value())
                light.color = Renderer::ConvertSRGBToLinear(glm::clamp(glm::vec3(*color / 255.0), 0.0f, 1.0f));
    }

    glm::vec3 CalculateSunDirection(float pitchDegrees, float yawDegrees)
    {
        // The angles say where the light goes; the sun is the other way.
        return -(CalculateAnglesRotation(glm::dvec3(pitchDegrees, yawDegrees, 0.0)) * Core::LocalForward);
    }

    Renderer::Sun ReadMapSun(const MapEntity& world)
    {
        // The defaults: an afternoon sun from the side and above, a little warm.
        Renderer::Sun sun;
        glm::dvec3 angles(DefaultSunAngles);
        if (const std::string* text = FindProperty(world, "sun_angles"); text != nullptr)
            angles = ParseVectorProperty(*text).value_or(angles);

        sun.pitchDegrees = static_cast<float>(angles.x);
        sun.yawDegrees = static_cast<float>(angles.y);
        sun.towardsSun = CalculateSunDirection(sun.pitchDegrees, sun.yawDegrees);

        sun.color = Renderer::ConvertSRGBToLinear(DefaultSunColor / 255.0f);
        if (const std::string* text = FindProperty(world, "sun_color"); text != nullptr)
            if (const std::optional<glm::dvec3> color = ParseVectorProperty(*text); color.has_value())
                sun.color = Renderer::ConvertSRGBToLinear(glm::clamp(glm::vec3(*color / 255.0), 0.0f, 1.0f));

        sun.intensity = static_cast<float>(ReadNumberProperty(world, "sun_intensity", sun.intensity));

        sun.skyColor = Renderer::ConvertSRGBToLinear(DefaultSkyColor / 255.0f);
        if (const std::string* text = FindProperty(world, "sky_color"); text != nullptr)
            if (const std::optional<glm::dvec3> color = ParseVectorProperty(*text); color.has_value())
                sun.skyColor = Renderer::ConvertSRGBToLinear(glm::clamp(glm::vec3(*color / 255.0), 0.0f, 1.0f));
        sun.skyIntensity = static_cast<float>(ReadNumberProperty(world, "sky_intensity", sun.skyIntensity));

        return sun;
    }

    Renderer::Fog ReadMapFog(const MapEntity& world)
    {
        Renderer::Fog fog;
        fog.color = Renderer::ConvertSRGBToLinear(DefaultFogColor / 255.0f);
        if (const std::string* text = FindProperty(world, "fog_color"); text != nullptr)
            if (const std::optional<glm::dvec3> color = ParseVectorProperty(*text); color.has_value())
                fog.color = Renderer::ConvertSRGBToLinear(glm::clamp(glm::vec3(*color / 255.0), 0.0f, 1.0f));

        // Half is left after the distance: exp(-density * distance) = 1/2, so density = ln 2 / distance; the same for the
        // height in which the density halves.
        const double distance = Core::MapUnitsToMeters(ReadNumberProperty(world, "fog_distance", DefaultFogDistance));
        const double height = Core::MapUnitsToMeters(ReadNumberProperty(world, "fog_height", DefaultFogHeight));
        fog.density = distance > 0.0 ? static_cast<float>(std::numbers::ln2 / distance) : 0.0f;
        fog.heightFalloff = height > 0.0 ? static_cast<float>(std::numbers::ln2 / height) : 0.0f;
        fog.baseHeight = static_cast<float>(Core::MapUnitsToMeters(ReadNumberProperty(world, "fog_base", 0.0)));

        return fog;
    }

    std::optional<MapLight> ReadMapLight(const MapEntity& entity)
    {
        const std::string* className = FindProperty(entity, "classname");
        if (className == nullptr || (*className != "point_light" && *className != "spot_light"))
            return std::nullopt;

        MapLight result;
        Renderer::Light& light = result.light;
        light.isStatic = true;

        if (const std::string* origin = FindProperty(entity, "origin"); origin != nullptr)
            if (const std::optional<glm::dvec3> position = ParseVectorProperty(*origin); position.has_value())
                result.transform.position = ConvertMapPosition(*position);

        const bool isSpot = *className == "spot_light";
        if (isSpot)
            light.intensity = DefaultSpotIntensity;
        ReadLightProperties(entity, light);

        if (isSpot)
        {
            light.type = Renderer::LightType::Spot;
            result.transform.rotation = ReadSpotRotation(entity);

            // The inner angle cannot be wider than the outer one: the light would end before it started to fade.
            const double outerDegrees = ReadNumberProperty(entity, "cone", glm::degrees(double{light.outerConeAngle}));
            const double innerDegrees =
                ReadNumberProperty(entity, "inner_cone", glm::degrees(double{light.innerConeAngle}));
            light.outerConeAngle = glm::radians(static_cast<float>(outerDegrees));
            light.innerConeAngle = glm::min(glm::radians(static_cast<float>(innerDegrees)), light.outerConeAngle);
        }

        return result;
    }
}
