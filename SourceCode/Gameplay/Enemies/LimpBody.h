#pragma once

#include "Core/Scene/Transform.h"
#include "Core/Scene/Transform.h"
#include "Physics/Ragdoll.h"
#include "Renderer/Assets/ModelStore.h"

#include <entt/entt.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

// The limp body of a dead monster: the skeleton of its model hung on a ragdoll (see Physics/Ragdoll.h).
//
// The ragdoll is made in the pose the monster died in, a ball at every joint that matters. From then on the balls fall, and
// the bones follow them: the skeleton is cut into stiff pieces (the hindquarters, the chest, the neck, the upper part of a
// leg...), each lying between two balls or, the wide ones, on three. How a piece has turned since the death is read from its
// balls, and every joint of the piece turns with it.
namespace Abomination::Gameplay
{
    // A ball of the ragdoll as the shape of a monster describes it: at a joint of the model (a part of its name), moved by
    // offset (meters in the model as it stands: right, up, back).
    struct LimpPointShape
    {
        std::string_view joint;
        glm::vec3 offset{0.0f};
        float radius = 0.04f;
        float mass = 1.0f;
    };

    // The distance between two balls, as parts of what it is in the standing model: 1 to 1 is a bone.
    struct LimpStickShape
    {
        std::size_t first = 0;
        std::size_t second = 0;
        float shortest = 1.0f;
        float longest = 1.0f;
    };

    // A stiff piece of the skeleton (see Physics::RagdollPiece): its bone from ball first to ball second; the three balls a
    // wide piece is read by; the earlier piece it hangs from; how far it swings from where it is in the standing model
    // (degrees); and the joints of the model that move with it (parts of their names): a joint no piece names goes with its
    // parent joint.
    struct LimpPieceShape
    {
        std::size_t first = 0;
        std::size_t second = 0;
        std::array<std::size_t, 3> frame{Physics::NoPoint, Physics::NoPoint, Physics::NoPoint};
        std::size_t parent = 0;
        float backward = 0.0f;
        float forward = 0.0f;
        float left = 0.0f;
        float right = 0.0f;
        std::span<const std::string_view> joints;
    };

    // How a kind of monster falls apart into balls and pieces.
    struct LimpShape
    {
        std::span<const LimpPointShape> points;

        // Balls that make one solid thing: every two of a group keep their distance. The first is that of the first piece, the
        // second that of the second.
        std::span<const std::span<const std::size_t>> solids;
        std::span<const LimpStickShape> sticks;
        std::span<const LimpPieceShape> pieces;
    };

    // The pieces of the dog that others ask for (numbers in LimpShape::pieces).
    namespace DogLimpPiece
    {
        inline constexpr std::size_t Rear = 0;
        inline constexpr std::size_t Chest = 1;
        inline constexpr std::size_t Head = 3;
        inline constexpr std::size_t UpperArmLeft = 4;
        inline constexpr std::size_t UpperArmRight = 6;
        inline constexpr std::size_t ThighLeft = 8;
        inline constexpr std::size_t ThighRight = 11;
    }

    // The dog: 26 balls, 16 pieces.
    [[nodiscard]] const LimpShape& GetDogLimpShape();

    // Component of a dead monster.
    struct LimpBody
    {
        Physics::Ragdoll ragdoll;

        // As the monster died: how every piece was turned, and where its first ball was.
        std::vector<glm::mat3> turnsAtDeath;
        std::vector<glm::vec3> placesAtDeath;

        // For every joint of the model: its piece, and its matrix in the world as the monster died.
        std::vector<std::size_t> jointPieces;
        std::vector<glm::mat4> jointsAtDeath;
    };

    // The body of a monster that dies in the pose jointMatrices (see Renderer::ModelPose), modelToWorld from the coordinates
    // of the model file to the world, flying with velocity. Nothing if the skeleton lacks a joint of the shape (another model,
    // a missing file).
    [[nodiscard]] std::optional<LimpBody> CreateLimpBody(const LimpShape& shape, const Renderer::SkeletonData& skeleton,
                                                         std::span<const glm::mat4> jointMatrices,
                                                         const glm::mat4& modelToWorld, const glm::vec3& velocity);

    // The matrix of every joint in the world now, interpolationFactor of the way from the last tick but one to the last.
    void CalculateLimpJoints(const LimpBody& body, float interpolationFactor, std::vector<glm::mat4>& joints);

    // Every piece as it lies now: its middle, and how it is turned against the standing model.
    [[nodiscard]] std::vector<Core::Transform> FindLimpPieces(const LimpBody& body);

    // Where a ray (direction of length 1) meets the body first, nearer than maximumDistance: a little around its balls. The
    // box around a body lying with its legs stretched is mostly air.
    [[nodiscard]] std::optional<double> IntersectLimpBody(const LimpBody& body, const glm::dvec3& origin,
                                                          const glm::dvec3& direction, double maximumDistance);

    // Once per frame, after the animators: the pose of every limp body (its Renderer::ModelPose).
    void PoseLimpBodies(entt::registry& registry, const Renderer::ModelStore& models, float interpolationFactor);
}
