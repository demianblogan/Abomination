#pragma once

#include <glm/vec3.hpp>

namespace Abomination::Renderer
{
    // How a light spreads.
    enum class LightType
    {
        // Into every direction from one point: a torch, a candle, a brazier.
        Point,

        // In a cone along the direction the entity faces (Core::LocalForward turned by its rotation): a lantern with a
        // shutter, the flashlight.
        Spot,
    };

    // Component: "this entity gives light". Together with Core::Transform (where it is and, for a spot, where it points)
    // it lights every surface within its range.
    //
    // Light from a point weakens with the square of the distance: at 2 m a surface gets a quarter of the light it gets at
    // 1 m, because the same light is spread over a sphere 4 times as large. intensity is the light at 1 m, in the units of
    // the sun (3 makes a white surface facing it fully white). A real light reaches forever but less and less;
    // range is where it is faded out completely, so a light costs nothing beyond it.
    struct Light
    {
        LightType type = LightType::Point;

        // Linear values (an sRGB color picked in the editor is converted when the map is loaded).
        glm::vec3 color{1.0f};

        float intensity = 5.0f;

        // Meters.
        float range = 10.0f;

        // Only for a spot: the angles from its axis to the edge of the cone, in radians. Inside the inner angle the light
        // is full; between the two it fades to nothing at the outer one, so the edge of the circle of light is soft.
        // 20 and 30 degrees.
        float innerConeAngle = 0.34906585f;
        float outerConeAngle = 0.52359878f;

        // A light of the level that never moves: its light on the faces of the level is baked into the lightmap (see
        // Baking::BakeDirectLight), so the Lit shader does not light those faces with it again. The muzzle flash is not.
        bool isStatic = false;

        // How large the source is (meters): a flame, the panes of a lantern. Shadows of a larger source have softer edges
        // (the baker aims its rays at points spread this far around the light).
        float radius = 0.05f;

        // A spot that throws shadows of everything in its cone, drawn every frame into a shadow map (see ShadowMap.h): the
        // flashlight. One light at a time has one (the first found); a static light has its shadows baked instead.
        bool castsShadows = false;
    };

    // How much of the light of a light reaches a point distanceSquared (meters^2) away, without a spot's cone: weaker
    // with the square of the distance, closer than 10 cm no stronger (the light would grow without bound), and faded to
    // 0 at its range by the window of Unreal Engine 4, (1 - (d / range)^4)^2, which hardly changes it nearer. The same as
    // ReachLight of Lit.frag; the baker and the choice of the fires of a face use it.
    [[nodiscard]] inline float CalculateLightFalloff(float range, float distanceSquared) noexcept
    {
        const float ratioSquared = distanceSquared / (range * range);
        const float window = ratioSquared >= 1.0f ? 0.0f : 1.0f - ratioSquared * ratioSquared;
        return window * window / (distanceSquared > 0.01f ? distanceSquared : 0.01f);
    }

    // The sun of a level: a light infinitely far away, so it comes from the same direction everywhere and does not weaken
    // with the distance. The level reads it from its map (see World::ReadMapSun); the sky shows it, and its light is
    // baked into the lightmaps, where roofs stop it (until then it lights only as a preview, see
    // RenderSettings::sunPreview).
    struct Sun
    {
        // Towards the sun, in the axes of the world (length 1).
        glm::vec3 towardsSun{0.0f, 1.0f, 0.0f};

        // The angles of the map it was made from (sun_angles: pitch down from the horizon, yaw as the angle of an
        // entity, degrees), kept for the Renderer window, which moves the sun by them.
        float pitchDegrees = 90.0f;
        float yawDegrees = 0.0f;

        // Linear values, and the light on a surface facing it (3 lights a white surface fully).
        glm::vec3 color{1.0f};
        float intensity = 3.0f;

        // The light of the sky around the sun (sky_color, sky_intensity): what an open floor gets from the whole sky, in
        // the same units. It is baked too: a surface gets as much of it as it sees of the sky (see Baking::BakeLightmap).
        glm::vec3 skyColor{1.0f};
        float skyIntensity = 1.0f;
    };
}
