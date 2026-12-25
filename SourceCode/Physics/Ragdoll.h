#pragma once

#include "World/BrushGrid.h"

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <span>
#include <vector>

// The limp body of a dead monster: it falls from the pose it died in, bends in its joints, hangs over the edges of steps
// and lies down as the floor lets it.
//
// The body is a handful of small balls at its joints (points), and rules about the distances between them (sticks):
//
//        head o---o neck            a bone is a stick of one length: its two points keep that distance;
//                  \                a limit is a stick that may be shorter or longer;
//          shoulder o------o hip    a piece is a stiff part of the skeleton between two points (a thigh): it swings around
//                   |      |        its first point, but only so far forwards, backwards and to the sides of where it is in
//              knee o      o knee   the standing body, as seen from the piece it hangs from: a knee folds one way only,
//                  /        \       and a head does not turn around.
//             paw o          o paw
//
// Every step the points fall on their own, as if nothing held them, and then every rule moves its points the shortest way
// back to where it holds. One rule breaks another a little, so they are gone through several times, and the steps are
// small. The velocity of a point is what is left of its way: a bone that pulled it back has slowed it down by that. This
// is called position based dynamics (Müller and others, 2007); the bodies of the first Hitman (Jakobsen, 2001) fell like
// this too. It cannot blow up, as bodies held together by forces do, and needs no matrices of inertia: a stiff group of
// points turns like a solid thing by itself.
namespace Abomination::Physics
{
    // A ball at a joint of the body.
    struct RagdollPoint
    {
        // Meters. positionBefore: where it was at the start of the last tick, to draw it between two ticks.
        glm::vec3 position{0.0f};
        glm::vec3 positionBefore{0.0f};
        glm::vec3 velocity{0.0f};

        // How far from surfaces it stays.
        float radius = 0.04f;

        // How heavy it is against the others (any unit): a rule moves the lighter of two points more.
        float mass = 1.0f;
    };

    // The distance between two points stays from shortest to longest (meters): equal for a bone, apart for a limit.
    struct RagdollStick
    {
        std::size_t first = 0;
        std::size_t second = 0;
        float shortest = 0.0f;
        float longest = 0.0f;
    };

    inline constexpr std::size_t NoPoint = static_cast<std::size_t>(-1);

    // A stiff part of the skeleton: the bone from the point first, the joint it turns around, to the point second.
    //
    // How it is turned against the standing body is read from the points: a wide piece from the three points of frame; a
    // thin one (frame of NoPoint) has turned with its parent, and the shortest way from there to where its bone points.
    struct RagdollPiece
    {
        std::size_t first = 0;
        std::size_t second = 0;
        std::array<std::size_t, 3> frame{NoPoint, NoPoint, NoPoint};

        // The piece it hangs from, an earlier one. The first piece hangs from nothing and swings freely.
        std::size_t parent = 0;

        // How far it swings from where it is in the standing body (radians): towards forwardAxis, away from it, against
        // sideAxis (to the left) and along it (to the right). A leg swings farther inwards, under the body, than outwards.
        float forward = 0.0f;
        float backward = 0.0f;
        float left = 0.0f;
        float right = 0.0f;

        // In the standing body: the way of the bone, forwards (for a leg; up for a neck) and to the right, at right angles
        // and of length 1; and the axes of frame.
        glm::vec3 bone{0.0f, -1.0f, 0.0f};
        glm::vec3 forwardAxis{0.0f, 0.0f, -1.0f};
        glm::vec3 sideAxis{1.0f, 0.0f, 0.0f};
        glm::mat3 standingFrame{1.0f};

        // The points that turn with it (all that hang on it), and those of its parent, which are turned the other way.
        std::vector<std::size_t> points;
        std::vector<std::size_t> parentPoints;
    };

    // The axes a wide piece is read by: from the first point to the second, across the three points, and at right angles.
    [[nodiscard]] glm::mat3 CalculatePieceFrame(const glm::vec3& first, const glm::vec3& second, const glm::vec3& third);

    // Values a designer tunes.
    struct RagdollSettings
    {
        // How well it slides: a point pressed onto a surface loses this part of the pressing speed along the surface (0: ice).
        float friction = 0.8f;

        // How stiff the flesh is. The part of its motion against the rest of the body a point loses
        // every second (small: the legs whip about like ropes); and the part of its swing a piece goes back every second
        // towards where it is in the standing body, as sinews pull it.
        float jointDamping = 16.0f;
        float jointStiffness = 0.3f;

        // The part of its speed a point loses every second in the air. After calmDelay seconds it grows by calmGrowth every
        // second, up to maximumDamping: a body rolling on and on, or trembling in a corner, comes to rest.
        float damping = 0.4f;
        float calmDelay = 2.0f;
        float calmGrowth = 1.5f;
        float maximumDamping = 6.0f;

        // Asleep, the body costs nothing. It falls asleep once no point has left a ball of sleepDistance (meters) around
        // the place it was at for sleepDelay seconds. After calmDelay the ball grows by sleepGrowth of itself every second:
        // a body that trembles on an edge does not do so forever.
        float sleepDistance = 0.012f;
        float sleepDelay = 0.5f;
        float sleepGrowth = 0.5f;

        // Whatever it does, it falls asleep this long after the last push (seconds): one body in a few hundred ends wedged
        // where the rules and the level never agree.
        float longestTime = 10.0f;

        // The steps a tick is cut into, and how many times the rules are gone through in each.
        int stepsPerTick = 4;
        int iterations = 4;
    };

    struct Ragdoll
    {
        std::vector<RagdollPoint> points;
        std::vector<RagdollStick> sticks;
        std::vector<RagdollPiece> pieces;

        bool isAsleep = false;

        // Seconds since it began to fall or was last pushed; and since the places below were taken.
        float age = 0.0f;
        float stillTime = 0.0f;
        std::vector<glm::vec3> stillPlaces;
    };

    // How every piece is turned against the standing body, with the points at positions (one for each).
    [[nodiscard]] std::vector<glm::mat3> CalculatePieceTurns(const Ragdoll& ragdoll, std::span<const glm::vec3> positions);

    // How far a piece swings now from where it is in the standing body (radians): x forwards, y to the right.
    [[nodiscard]] glm::vec2 MeasurePieceSwing(const Ragdoll& ragdoll, std::size_t piece);

    // Moves the points to where all the rules hold, without giving them any speed: a pose of an animation breaks them a little.
    // Once, before the first UpdateRagdoll.
    void RelaxRagdoll(Ragdoll& ragdoll);

    // Moves every point that starts inside a wall or a floor (a paw of the pose it died in) out of it: back on the way from
    // center, a place inside the body that is free. Once, before the first UpdateRagdoll.
    void FreeRagdoll(Ragdoll& ragdoll, World::BrushSet brushes, const glm::vec3& center);

    // A blow at place: the points within reach (meters) get velocity, the nearer the more. Wakes the body.
    void PushRagdoll(Ragdoll& ragdoll, const glm::vec3& place, const glm::vec3& velocity, float reach);

    // Once per tick (tickDuration, seconds): the body falls, bends and slides through the level; nothing when it sleeps.
    // gravity: meters per second squared, downwards.
    void UpdateRagdoll(Ragdoll& ragdoll, World::BrushSet brushes, const RagdollSettings& settings, float gravity,
                       float tickDuration);
}
