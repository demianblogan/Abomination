#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace Abomination::Gameplay
{
    // A hit marker: four short diagonal lines around the crosshair that flash for a moment when a shot hurts something,
    // moving a little outwards (or inwards) and fading out. Sizes are in dp: pixels in a window 1080 pixels high (see
    // UI::HUD).
    struct HitMarkerSettings
    {
        glm::vec4 color{1.0f, 1.0f, 1.0f, 1.0f};

        // How long one line is, how far from the circle it starts, and how far it moves during the marker (negative:
        // towards the middle).
        float lineLength = 15.0f;
        float startGap = 3.0f;
        float travelDistance = 6.0f;

        // Seconds from appearing to gone.
        float duration = 0.18f;

        float thickness = 2.0f;
    };

    // How the crosshair of a weapon looks. Every weapon has its own (see Weapon). The shotgun: an unseen circle as wide
    // as the spread of its pellets, four corner marks on its diagonals and a dot in the middle, all with a dark outline;
    // every pellet that hits shows as a red dot where it flew, and a kill throws the corners out. The axe: the dot, and a
    // small ring while something is within reach. Sizes are in dp, like the hit markers.
    struct CrosshairSettings
    {
        glm::vec4 color{1.0f, 1.0f, 1.0f, 0.85f};

        // The ring of the axe (see axeRingRadius): how thick its line is.
        float circleThickness = 1.5f;

        // The corner marks of the shotgun: each two arms meeting at a point on a diagonal, just outside the circle of the
        // spread, so every pellet lands between the marks. How long an arm is, how thick, and the angle between the two
        // arms (radians; 120 degrees: a wide, flat mark).
        float cornerLength = 9.0f;
        float cornerThickness = 2.0f;
        float cornerAngle = 2.0943951f;

        // The dark outline around the corners and the dot (not black: it softens them on dark walls too), and how wide.
        glm::vec4 outlineColor{0.07f, 0.06f, 0.05f, 0.8f};
        float outlineThickness = 1.0f;

        // A pellet that hit something with health: a dot inside the circle where it flew. Its color, its radius, and how
        // long it takes to fade out.
        glm::vec4 pelletHitColor{0.9f, 0.12f, 0.08f, 1.0f};
        float pelletHitRadius = 2.5f;
        float pelletHitDuration = 0.45f;

        // A shot of the shotgun that killed: the corners spring away from the middle and back. How hard they are thrown
        // (dp per second) and how stiff their spring is (see Core::UpdateDampedSpring): 450 and 260 throw them about
        // 12 dp out.
        float killKick = 450.0f;
        float killStiffness = 260.0f;

        // The dot in the middle (0: none).
        float dotRadius = 1.5f;

        // With the axe in the hands there is no spread: only the dot, and a small ring of this radius (dp) around it while
        // something is within reach of a blow (see Axe::hasTargetInReach).
        float axeRingRadius = 8.0f;

        // The pulse of a shot: the circle widens and springs back. How hard a shot kicks it (the part of its radius per
        // second: 3 widens it by about a tenth) and how stiff the spring is (see Core::UpdateDampedSpring).
        float pulseKick = 3.0f;
        float pulseStiffness = 200.0f;

        // The markers of a blow of the axe that hurt and of one that killed.
        HitMarkerSettings hitMarker;
        HitMarkerSettings killMarker{
            .color = {1.0f, 0.15f, 0.1f, 1.0f},
            .lineLength = 20.0f,
            .travelDistance = 9.0f,
            .duration = 0.35f,
            .thickness = 3.0f,
        };
    };

    // The radius on the screen (pixels) of a cone of half angle spreadAngle around the middle of the view: where the
    // cone crosses the screen. verticalFOV is the vertical field of view of the camera (radians), screenHeight the
    // height of the screen in pixels. The middle of the screen is at distance 1 from the eyes in the units where the top
    // edge is tan(verticalFOV / 2) above the middle; the cone reaches tan(spreadAngle) there.
    [[nodiscard]] float CalculateSpreadRadiusOnScreen(float spreadAngle, float verticalFOV, float screenHeight);

    // Where a pellet flying in direction is seen inside the circle of the spread: x to the right, y down (as on the
    // screen), in parts of the radius of the circle (1: on its edge). forward and up are the directions of the view the
    // shot was fired with, spreadAngle the half angle of the cone (radians). 0 for a cone of no width.
    [[nodiscard]] glm::vec2 CalculatePelletSpreadOffset(const glm::vec3& direction, const glm::vec3& forward,
                                                        const glm::vec3& up, float spreadAngle);
}
