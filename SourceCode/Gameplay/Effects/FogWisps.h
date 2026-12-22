#pragma once

#include "Core/Math/Random.h"
#include "Renderer/Assets/TextureStore.h"
#include "Renderer/FogWispRenderer.h"
#include "World/BrushGrid.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <vector>

// Wisps of fog creeping over the ground with the wind. The fog of the map itself is even everywhere, so nothing of it is
// seen to move; the wisps are patches a little thicker than the rest. They live only around the eyes, only under the open
// sky (see IsUnderSky), and only where there is room for them, so none reaches through a wall into a house. Only for the
// eyes.
namespace Abomination::Gameplay
{
    // Values a designer tunes (in the Wind tab of the World window). Meters, seconds.
    struct FogWispSettings
    {
        // How many there are around the eyes, and within how many meters.
        int count = 90;
        float radius = 34.0f;

        // How much a wisp hides, seen all the way through its thickest part (0..1), and how much brighter it is than the
        // fog of the map: as bright as that fog it was not seen on the dark stones of the square.
        float opacity = 0.65f;
        float brightness = 2.4f;

        // How far the smallest and the largest wisp reach to the sides (x) and up (y).
        glm::vec2 smallestReach{2.0f, 0.7f};
        glm::vec2 largestReach{4.5f, 1.6f};

        // How fast the strongest gust carries them (meters per second).
        float speed = 0.8f;

        // The shortest and the longest life, and how long a wisp takes to come and to go.
        float shortestLife = 14.0f;
        float longestLife = 26.0f;
        float fadeTime = 3.0f;
    };

    struct FogWisp
    {
        // The middle of its foot: on the ground (or on the water).
        glm::vec3 foot{0.0f};

        // How far it reaches along its two level axes and up, and its turn around the vertical (radians).
        glm::vec3 reach{1.0f, 1.0f, 1.0f};
        float turn = 0.0f;

        float age = 0.0f;
        float lifetime = 1.0f;

        // How much of it is there: 0..1, towards 1 while it lives and towards 0 once it leaves (it grew old, or the wind
        // carries it into a wall or under a roof).
        float presence = 0.0f;
        bool isLeaving = false;

        // The height of the ground ahead, which the foot follows smoothly, and the seconds to the next look at it.
        float groundHeight = 0.0f;
        float secondsToLook = 0.0f;

        // Which part of the noise it shows (whole numbers, see FogWisp.frag), so no two look the same.
        glm::vec2 pattern{0.0f};
    };

    struct FogWisps
    {
        FogWispSettings settings;
        Renderer::TextureHandle texture;
        std::vector<FogWisp> wisps;
        Core::Random random;

        // The next update fills the place at once with wisps in the middle of their lives (the start of a level, when
        // nobody should see them all come together).
        bool isFillingDue = true;
    };

    // What the wisps creep over and stop at (see World::Level::GetShotBrushes and GetWaterBrushes).
    struct WispGround
    {
        World::BrushSet walls;
        World::BrushSet water;
    };

    // Where the foot of a wisp reaching so far to the sides (meters) would be at place: the ground or the water under it
    // or a little over it; nothing if there is none, if it is not under the open sky, or if a wall stands too close.
    [[nodiscard]] std::optional<glm::vec3> FindWispPlace(const WispGround& ground, const glm::vec3& place,
                                                         float reach);

    // Carries the wisps with the wind by deltaTime (seconds), lets the ones leave that would run into a wall or under a
    // roof, and makes new ones around the eyes. windTime: see CalculateGust.
    void UpdateFogWisps(FogWisps& fogWisps, const WispGround& ground, const glm::vec3& eyes, float windTime,
                        float deltaTime);

    // Replaces the contents of volumes by the wisps worth drawing, the farthest from the camera first (see
    // Renderer::FogWispRenderer).
    void CollectFogWispVolumes(const FogWisps& fogWisps, const glm::vec3& cameraPosition,
                               std::vector<Renderer::FogWispVolume>& volumes);

    // Removes every wisp (when the level is replaced or starts again); the next update fills the place anew.
    void ClearFogWisps(FogWisps& fogWisps);
}
