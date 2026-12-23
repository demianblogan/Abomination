#pragma once

#include "Core/Math/Random.h"
#include "Renderer/Assets/TextureStore.h"
#include "Renderer/Sprites/SpriteBatch.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <span>
#include <vector>

// The flies over the bodies of the level, whose buzzing WorldSounds plays: a handful round every body near the player, each
// darting from one place in the air over it to the next. Only for the eyes: nothing hits them, they hit nothing.
namespace Abomination::Gameplay
{
    struct FlySettings
    {
        int countPerBody = 7;

        // Flies are there only round the bodies this near to the eyes (meters): farther away one is smaller than a pixel.
        float reach = 14.0f;

        // The air over a body they fly in: this far to the sides, and from this low to this high over it (meters).
        float radius = 0.6f;
        float lowest = 0.12f;
        float highest = 0.95f;

        // How hard a fly pulls towards the place it wants to be (meters per second squared) and how fast the air slows it
        // down (the part of its speed lost per second): it flies at about pull / drag meters per second.
        float pull = 11.0f;
        float drag = 7.0f;

        // Half the size of the picture of a fly, its wings included (meters): larger than a real one, or none would be seen.
        float halfSize = 0.016f;
    };

    struct Fly
    {
        // From the body it flies over (meters).
        glm::vec3 offset{0.0f};
        glm::vec3 velocity{0.0f};
        glm::vec3 goal{0.0f};

        // Until it changes its mind and flies elsewhere (seconds).
        float secondsToTurn = 0.0f;

        // Where it was drawn the frame before (see SpriteBatch::AddSolidQuad).
        std::optional<Renderer::QuadPlace> drawnPlace;
    };

    // The flies of one body.
    struct FlySwarm
    {
        glm::vec3 body{0.0f};
        std::vector<Fly> flies;
    };

    struct Flies
    {
        FlySettings settings;
        Renderer::TextureHandle texture;
        std::vector<FlySwarm> swarms;
        Core::Random random;
    };

    // Moves the flies by deltaTime (seconds): those of the bodies near the eyes; the others are gone until the player is back.
    void UpdateFlies(Flies& flies, std::span<const glm::vec3> bodies, const glm::vec3& eyes, float deltaTime);

    // Adds every fly as a solid quad that faces the camera, its head the way it flies on the screen.
    void AddFlySprites(Flies& flies, const glm::mat4& viewMatrix, Renderer::SpriteBatch& batch);

    // For another level.
    void ClearFlies(Flies& flies);
}
