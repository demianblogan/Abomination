#pragma once

#include "Core/Math/Random.h"
#include "Gameplay/Effects/Wind.h"
#include "Renderer/Assets/TextureStore.h"
#include "Renderer/Sprites/SpriteBatch.h"

#include <glm/vec3.hpp>

#include <array>
#include <optional>
#include <vector>

// Crows in the sky, never near the player: a flock that always circles over the highest building of the level (the tower of
// the chapel: it shows from afar where to go), and now and then one, two or three that cross the sky from somewhere to
// somewhere, on a winding way, coming and going where the player does not see it. A crow is put
// together from six flat quads in the world (a body seen from above, a body seen from its side, two wings of two parts
// each), and its wings really beat, so it is right from every side and turns towards nobody. Only for the eyes.
namespace Abomination::Gameplay
{
    // Values a designer tunes (in the Wind tab of the World window). Meters, seconds.
    struct CrowSettings
    {
        // The flock: how many, and how high they fly over the highest point of the level (below 0: under it).
        int count = 8;
        float lowestHeight = -14.0f;
        float highestHeight = 5.0f;

        // The circles the crows of the flock fly around that point.
        float smallestCircle = 8.0f;
        float largestCircle = 24.0f;

        float speed = 7.0f;

        // The ones that pass: the seconds between two of them (or two groups), how many come together at most, how far from
        // the eyes their way begins and ends, how high over the eyes it goes and how fast.
        float shortestPause = 6.0f;
        float longestPause = 18.0f;
        int largestGroup = 3;
        float passingDistance = 110.0f;
        float passingLowestHeight = 14.0f;
        float passingHighestHeight = 30.0f;
        float passingSpeed = 9.5f;

        // Strokes of the wings per second.
        float strokeRate = 3.0f;

        // How much larger than a real crow (half a meter from beak to tail) they are: that far away a real one is a dot.
        float size = 1.6f;
    };

    struct Crow
    {
        // The quads of a crow.
        static constexpr int QuadCount = 6;

        // A crow of the flock: its circle around the middle, where it is on it (radians), its radius, its height over the
        // middle, which way round (1 or -1), and how much faster than the others it is.
        float angle = 0.0f;
        float circle = 15.0f;
        float height = 0.0f;
        float turning = 1.0f;
        float haste = 1.0f;

        // How far it has climbed over its height to pass over a roof or a tower in its way.
        float climb = 0.0f;
        float secondsToLook = 0.0f;
        bool isBlocked = false;

        glm::vec3 position{0.0f};
        glm::vec3 forward{0.0f, 0.0f, -1.0f};

        // How far it leans to its right in a turn (radians), and how much of it is there, 0..1: one that passes grows out
        // of a dot as it comes and shrinks into one as it goes.
        float lean = 0.0f;
        float presence = 1.0f;

        // The wings: where they are in their stroke (radians), how wide they beat now (0: spread still, gliding, .. 1), and
        // how long it goes on beating or gliding.
        float stroke = 0.0f;
        float beating = 1.0f;
        bool isBeating = true;
        float secondsToChange = 0.0f;

        // Where its quads were drawn the frame before (see Renderer::SpriteBlend::Solid).
        std::optional<std::array<Renderer::QuadPlace, QuadCount>> drawnPlaces;
    };

    // A crow that passes: it steers to its goal, swaying off its way in long waves, and is gone when it gets there.
    struct PassingCrow
    {
        Crow crow;
        glm::vec3 goal{0.0f};

        // Some fly by the highest building first, half a turn around it, and then on to their goal.
        std::optional<glm::vec3> detour;

        // Its direction over the ground (radians, 0 along x), its height in the world before it sways and climbs, how long
        // it has flown, and where its waves begin (two for the direction, one for the height).
        float yaw = 0.0f;
        float height = 0.0f;
        float age = 0.0f;
        glm::vec3 waves{0.0f};
        bool isLeaving = false;
    };

    struct Crows
    {
        CrowSettings settings;
        Renderer::TextureHandle texture;
        std::vector<Crow> flock;
        std::vector<PassingCrow> passing;

        // The seconds until the next ones pass.
        float secondsToPass = 2.0f;

        // The middle of the flock; none before the first update of a level, which finds it.
        std::optional<glm::vec3> middle;
        Core::Random random;
    };

    // The top of the highest thing built of walls (the sky does not count); none without any.
    [[nodiscard]] std::optional<glm::vec3> FindHighestPlace(const World::BrushSet& walls);

    // Flies the crows for deltaTime (seconds). eyes and look (the direction, length 1): so that the ones that pass come and go
    // unseen. walls: what the crows fly over (see World::Level::GetShotBrushes).
    void UpdateCrows(Crows& crows, const World::BrushSet& walls, const glm::vec3& eyes, const glm::vec3& look,
                     float windTime, float deltaTime);

    // The quads of a crow in the world: the body from above and from its side, then the inner and the outer part of the right
    // wing and of the left one.
    [[nodiscard]] std::array<Renderer::QuadPlace, Crow::QuadCount> CalculateCrowQuads(const Crow& crow, float size);

    // Adds the crows as solid quads and remembers where they were drawn. Once a frame.
    void AddCrowSprites(Crows& crows, Renderer::SpriteBatch& batch);

    // Removes the flock (when the level is replaced or starts again).
    void ClearCrows(Crows& crows);
}
