#include "Gameplay/Enemies/PackSteering.h"

#include "Core/Profiling/ProfileZone.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace Abomination::Gameplay
{
    namespace
    {
        // How far ahead it looks (seconds): 1.7 m at 8.5 m/s, a little more than the length of a dog.
        constexpr float LookAhead = 0.2f;

        // The directions tried, turned from the wanted one.
        constexpr std::array TurnAngles = {glm::radians(30.0f), glm::radians(60.0f), glm::radians(90.0f), glm::radians(120.0f)};

        // Boxes nearer than this to each other touch: the movement code leaves a hair between them.
        constexpr float TouchDistance = 0.01f;

        // Whether a point going from start by way enters a box around the origin. The box is as big as both boxes together, so
        // the point stands for the whole moving box. The classic slab test: along each axis the point is between the two
        // sides of the box from one part of the way (0..1) to another; it is in the box while it is between them on both.
        // For example, from (-3, 0) by (4, 0) into a box of half size 1: along x between -1 and 1 from 0.5 to 1, along z
        // all the time, so it enters at 0.5.
        bool EntersBox(const glm::vec3& start, const glm::vec3& way, const glm::vec3& halfSize)
        {
            float enter = 0.0f;
            float leave = 1.0f;
            for (const int axis : {0, 2})
            {
                if (std::abs(way[axis]) < 1e-5f)
                {
                    if (std::abs(start[axis]) >= halfSize[axis])
                        return false;
                    continue;
                }
                const float first = (-halfSize[axis] - start[axis]) / way[axis];
                const float second = (halfSize[axis] - start[axis]) / way[axis];
                enter = std::max(enter, std::min(first, second));
                leave = std::min(leave, std::max(first, second));
            }
            return enter < leave;
        }

        // direction turned around the vertical by angle.
        glm::vec3 Turn(const glm::vec3& direction, float angle)
        {
            const float sine = std::sin(angle);
            const float cosine = std::cos(angle);
            return {direction.x * cosine + direction.z * sine, 0.0f, direction.z * cosine - direction.x * sine};
        }

        // IsWayClear for others that move by moveTime seconds of their velocity in the meantime.
        bool IsClear(const glm::vec3& position, const glm::vec3& way, std::span<const PackMember> others,
                     const glm::vec3& halfExtents, float moveTime)
        {
            const glm::vec3 bothSizes = 2.0f * halfExtents - TouchDistance;
            return std::ranges::none_of(others, [&](const PackMember& other)
            {
                const glm::vec3 offset = position - other.position;
                // One on another floor, or the one under it, is not in the way.
                if (std::abs(offset.y) >= bothSizes.y)
                    return false;

                // Seen from the other, it moves by the difference of both ways.
                const glm::vec3 relativeWay = way - other.velocity * moveTime;
                const bool isInside = std::abs(offset.x) < bothSizes.x && std::abs(offset.z) < bothSizes.z;
                if (isInside)
                    return glm::dot(glm::vec3(offset.x, 0.0f, offset.z), relativeWay) < 0.0f;
                return EntersBox(offset, relativeWay, bothSizes);
            });
        }
    }

    bool IsWayClear(const glm::vec3& position, const glm::vec3& way, std::span<const PackMember> others,
                    const glm::vec3& halfExtents)
    {
        return IsClear(position, way, others, halfExtents, 0.0f);
    }

    std::optional<glm::vec3> SteerAroundPack(const glm::vec3& position, const glm::vec3& wanted, float speed,
                                             std::span<const PackMember> others, const glm::vec3& halfExtents, float& side,
                                             const std::function<bool(const glm::vec3& way)>& isFree)
    {
        PROFILE_ZONE();

        const float distance = speed * LookAhead;
        if (IsClear(position, wanted * distance, others, halfExtents, LookAhead))
            return wanted;

        // The smallest turn to one side (left: 1, right: -1) that leads past them.
        const auto findTurn = [&](float turnedTo) -> std::optional<float>
        {
            for (const float angle : TurnAngles)
            {
                const glm::vec3 way = Turn(wanted, turnedTo * angle) * distance;
                if (IsClear(position, way, others, halfExtents, LookAhead) && isFree(way))
                    return angle;
            }
            return std::nullopt;
        };

        const float firstSide = side == 0.0f ? 1.0f : side;
        std::optional<float> angle = findTurn(firstSide);
        float turnedTo = firstSide;
        if (!angle.has_value() || side == 0.0f)
        {
            const std::optional<float> otherAngle = findTurn(-firstSide);
            if (otherAngle.has_value() && (!angle.has_value() || *otherAngle < *angle))
            {
                angle = otherAngle;
                turnedTo = -firstSide;
            }
        }
        if (!angle.has_value())
            return std::nullopt;

        side = turnedTo;
        return Turn(wanted, turnedTo * *angle);
    }
}
