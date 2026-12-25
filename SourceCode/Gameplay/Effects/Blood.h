#pragma once

#include "Core/Math/Random.h"
#include "Renderer/Assets/TextureStore.h"
#include "Renderer/Sprites/SpriteBatch.h"
#include "World/ShotTargets.h"

#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

// Blood: dark drops that fly out of a wound, drawn long by their speed, fall, and leave stains of square texels on what
// they hit: the ground, the walls, a crate. Only for the eyes: nothing in the game depends on it.
//
// A wound bleeds two ways. Along the normal of the skin, back towards the player: a short splash that shows where the shot
// went in. And the way the shot or the blade went, out of the other side: most of it, and this is what stains the ground
// and the wall behind the body. Every drop strays from its way at random, so no two wounds are alike.
namespace Abomination::Gameplay
{
    struct BloodTextures
    {
        // A drop with its tail (the head at the right end), a scrap of flesh, and the stains from the smallest.
        Renderer::TextureHandle drop;
        Renderer::TextureHandle flesh;
        std::array<Renderer::TextureHandle, 3> stains;
    };

    [[nodiscard]] BloodTextures LoadBloodTextures(Renderer::TextureStore& textures);

    // Values a designer tunes (in the Effects tab of the World window). Speeds in meters per second.
    struct BloodSettings
    {
        // How many drops one pellet throws out (0: no blood at all), how fast the fastest of them fly, and how big the
        // drops and their stains are (1: as made).
        int dropCount = 11;
        float speed = 5.5f;
        float size = 1.0f;

        // Which part of the drops that hit something leave a stain, and how many stains there are before the oldest go.
        float stainChance = 0.6f;
        int maximumStainCount = 800;

        // Closer than this (meters), a shot tears scraps of flesh out too.
        float fleshDistance = 3.0f;
    };

    struct BloodDrop
    {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        float age = 0.0f;
        float halfSize = 0.01f;

        // How bright it is (a part of its texture): drops of one color looked like one lump.
        float shade = 1.0f;

        bool leavesStain = false;
        bool isFlesh = false;
        float rotation = 0.0f;
        float rotationSpeed = 0.0f;

        // Where it was drawn in the last frame, for its motion (see Renderer::SpriteBlend::Solid).
        std::optional<Renderer::QuadPlace> drawnPlace;
    };

    // A stain (or a scrap of flesh that lies there) on a surface: a flat quad, longer along the way the drop flew.
    struct BloodStain
    {
        glm::vec3 position{0.0f};
        glm::vec3 right{0.0f};
        glm::vec3 up{0.0f};
        Renderer::TextureHandle texture;
        float shade = 1.0f;
    };

    struct Blood
    {
        // Drops beyond this many are not thrown.
        static constexpr std::size_t MaximumDropCount = 1500;

        BloodTextures textures;
        BloodSettings settings;
        std::vector<BloodDrop> drops;

        // Oldest first.
        std::vector<BloodStain> stains;
        Core::Random random;
    };

    // A wound: where the skin was hit and the direction it faces there, where the pellet came out on the other side, and the
    // way the pellet or the blade went (directions of length 1).
    struct Wound
    {
        glm::vec3 entry{0.0f};
        glm::vec3 normal{0.0f, 1.0f, 0.0f};
        glm::vec3 exit{0.0f};
        glm::vec3 direction{0.0f, 0.0f, -1.0f};

        // How much blood (1: that of a pellet), and which part of it goes back along the normal.
        float amount = 1.0f;
        float backPart = 0.33f;

        // How many scraps of flesh are torn out along the direction.
        int fleshCount = 0;
    };

    void SpawnBlood(Blood& blood, const Wound& wound);

    // One drop of halfSize that always leaves a stain: what falls off a torn part of a body on its way.
    void ThrowDrop(Blood& blood, const glm::vec3& position, const glm::vec3& velocity, float halfSize);

    // Once per frame (deltaTime, seconds): the drops fly and fall; what they hit stops them, and gets a stain unless it is
    // water or the sky.
    void UpdateBlood(Blood& blood, const World::ShotTargets& targets, float deltaTime);

    // Adds the stains.
    void AddStainSprites(const Blood& blood, Renderer::SpriteBatch& batch);

    // Adds the drops, turned to the eyes. Solid, like the leaves in the wind: the fog between them and the eyes is drawn
    // over them, while see-through ones were drawn over the fog and shone through it.
    void AddBloodDropSprites(Blood& blood, const glm::vec3& eyes, Renderer::SpriteBatch& batch);

    void ClearBlood(Blood& blood);
}
