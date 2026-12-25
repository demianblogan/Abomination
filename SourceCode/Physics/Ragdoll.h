#pragma once

#include "World/BrushGrid.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <vector>

// The limp body of a dead monster: it falls from the pose it died in, bends in its joints, hangs over the edges of steps
// and lies down as the floor lets it.
//
// The body is a handful of small balls at its joints (points), and rules about the distances between them (sticks):
//
//        head o---o neck            a bone is a stick of one length: its two points keep that distance;
//                  \                a limit is a stick that may be shorter or longer, between two points that are not
//          shoulder o------o hip    neighbours: hip and paw never come nearer than a bent leg is short;
//                   |      |        a bend tells which way a knee goes: it never folds forwards.
//              knee o      o knee
//                  /        \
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

    // Which way a joint bends: middle (a knee) stays on one side of the line from root (the hip) to end (the paw), the side
    // the way from back to front of the body points to; isBackwards: the other side.
    struct RagdollBend
    {
        std::size_t root = 0;
        std::size_t middle = 0;
        std::size_t end = 0;
        std::size_t back = 0;
        std::size_t front = 0;
        bool isBackwards = false;
    };

    // Values a designer tunes.
    struct RagdollSettings
    {
        // How well it slides: a point pressed onto a surface loses this part of the pressing speed along the surface (0: ice).
        float friction = 0.8f;

        // The part of its speed a point loses every second in the air. After calmDelay seconds it grows by calmGrowth every
        // second, up to maximumDamping: a body rolling on and on, or trembling in a corner, comes to rest.
        float damping = 0.4f;
        float calmDelay = 2.0f;
        float calmGrowth = 1.5f;
        float maximumDamping = 6.0f;

        // Asleep, the body costs nothing. It falls asleep once no point has left a ball of sleepDistance (meters) around
        // the place it was at for sleepDelay seconds.
        float sleepDistance = 0.012f;
        float sleepDelay = 0.5f;

        // The steps a tick is cut into, and how many times the rules are gone through in each.
        int stepsPerTick = 4;
        int iterations = 4;
    };

    struct Ragdoll
    {
        std::vector<RagdollPoint> points;
        std::vector<RagdollStick> sticks;
        std::vector<RagdollBend> bends;

        bool isAsleep = false;

        // Seconds since it began to fall or was last pushed; and since the places below were taken.
        float age = 0.0f;
        float stillTime = 0.0f;
        std::vector<glm::vec3> stillPlaces;
    };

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
