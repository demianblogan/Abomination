#pragma once

#include "Core/Math/Random.h"
#include "Gameplay/Effects/Wind.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/Assets/TextureStore.h"
#include "Renderer/Sprites/SpriteBatch.h"

#include <entt/entt.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <vector>

// Dead leaves, twigs and straw on the ground, which the gusts of the wind lift, tumble along and let lie again; now and
// then a leaf falls from a tree. Flat things in the world, not billboards: they lie on the ground as it slopes and turn
// over in the air. They live only around the eyes and only under the open sky (see IsUnderSky). Only for the eyes.
namespace Abomination::Gameplay
{
    // Values a designer tunes (in the Wind tab of the World window). Meters, seconds.
    struct WindLitterSettings
    {
        // How many lie and fly around the eyes, and within how many meters.
        int count = 650;
        float radius = 22.0f;

        // Half the side of the smallest and of the largest piece.
        float smallestHalfSize = 0.07f;
        float largestHalfSize = 0.13f;

        // How much brighter than their picture they are: as dark as the ground they were not seen on it.
        float brightness = 1.7f;

        // The part of the pieces lying in the strongest gust that it lifts every second.
        float liftRate = 0.35f;

        // How fast the strongest gust carries them, and how fast they sink in still air (meters per second).
        float windSpeed = 3.2f;
        float sinkSpeed = 0.8f;

        // Leaves falling from the trees around the eyes, per second.
        float fallRate = 0.5f;
    };

    struct LitterPiece
    {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};

        // The axis it turns over around in the air and how fast (radians per second).
        glm::vec3 spinAxis{1.0f, 0.0f, 0.0f};
        float spinSpeed = 0.0f;

        // How it lies on the ground: once it has landed it turns to this quickly.
        glm::quat restRotation{1.0f, 0.0f, 0.0f, 0.0f};

        float halfSize = 0.07f;

        // Which picture of the texture it is (see Tools/TextureGenerator/LeafTextures.cs).
        int kind = 0;

        bool isFlying = false;

        // In the air: no sky where the wind carries it (a door, a roof), so the wind lets go of it and it sinks where it
        // is. Looked at now and then.
        bool isSheltered = false;
        float secondsToLook = 0.0f;

        // Where it was drawn the frame before, for its motion on the screen (see Renderer::SpriteBlend::Solid); none before
        // it is drawn for the first time.
        std::optional<Renderer::QuadPlace> drawnPlace;

        // How much of it is there, 0..1: it grows as it comes and shrinks as it goes.
        float presence = 0.0f;
        bool isLeaving = false;
    };

    struct WindLitter
    {
        // The leaves of the texture come first, the twig and the straw after them; only leaves fall from the trees.
        static constexpr int KindCount = 8;
        static constexpr int LeafKindCount = 6;

        WindLitterSettings settings;
        Renderer::TextureHandle texture;
        std::vector<LitterPiece> pieces;
        Core::Random random;

        // Where the trees of the level stand (see CollectTrees), and the leaves due to fall from them (less than one waits
        // for the next frames).
        std::vector<glm::vec3> trees;
        float fallsDue = 0.0f;

        // The next update fills the place at once with pieces lying about (the start of a level).
        bool isFillingDue = true;
    };

    // The feet of the trees standing in registry: its models whose file is named after a tree.
    [[nodiscard]] std::vector<glm::vec3> CollectTrees(const entt::registry& registry, const Renderer::ModelStore& models);

    // Lifts, carries and lays down the pieces for deltaTime (seconds), and strews new ones around the eyes in place of the
    // ones left behind. windTime: see CalculateGust.
    void UpdateWindLitter(WindLitter& litter, const WindGround& ground, const glm::vec3& eyes, float windTime,
                          float deltaTime);

    // Adds every piece as a solid flat quad, smaller as it goes away or near the radius, and remembers where it was drawn.
    // Once a frame, whether the wind blows or the game stands still.
    void AddLitterSprites(WindLitter& litter, const glm::vec3& cameraPosition, Renderer::SpriteBatch& batch);

    // Removes every piece and forgets the trees (when the level is replaced or starts again).
    void ClearWindLitter(WindLitter& litter);
}
