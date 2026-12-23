#include "Gameplay/Effects/Flies.h"

#include "Core/Profiling/ProfileZone.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Abomination::Gameplay
{
    namespace
    {
        // A fly keeps to its place this long (seconds): often only for a moment, that makes it dart.
        constexpr float ShortestTurn = 0.12f;
        constexpr float LongestTurn = 0.7f;

        // The flies are moved in steps no longer than this (seconds), or a slow frame would throw them far off.
        constexpr float LongestStep = 0.05f;

        // A place in the air over the body, as likely anywhere on a circle seen from above.
        [[nodiscard]] glm::vec3 ChoosePlace(const FlySettings& settings, Core::Random& random)
        {
            const float angle = random.GetFloat(0.0f, 2.0f * std::numbers::pi_v<float>);
            const float distance = settings.radius * std::sqrt(random.GetFloat(0.0f, 1.0f));
            return {std::cos(angle) * distance, random.GetFloat(settings.lowest, settings.highest), std::sin(angle) * distance};
        }

        [[nodiscard]] FlySwarm CreateSwarm(const glm::vec3& body, const FlySettings& settings, Core::Random& random)
        {
            FlySwarm swarm{.body = body, .flies = {}};
            for (int index = 0; index < settings.countPerBody; ++index)
            {
                const glm::vec3 place = ChoosePlace(settings, random);
                swarm.flies.push_back({.offset = place, .goal = place, .secondsToTurn = random.GetFloat(0.0f, LongestTurn),
                                       .drawnPlace = std::nullopt});
            }
            return swarm;
        }
    }

    void UpdateFlies(Flies& flies, std::span<const glm::vec3> bodies, const glm::vec3& eyes, float deltaTime)
    {
        PROFILE_ZONE();

        const FlySettings& settings = flies.settings;
        std::erase_if(flies.swarms, [&](const FlySwarm& swarm) { return glm::distance(swarm.body, eyes) > settings.reach; });
        for (const glm::vec3& body : bodies)
        {
            if (glm::distance(body, eyes) <= settings.reach && !std::ranges::contains(flies.swarms, body, &FlySwarm::body))
                flies.swarms.push_back(CreateSwarm(body, settings, flies.random));
        }

        const float step = std::min(deltaTime, LongestStep);
        for (FlySwarm& swarm : flies.swarms)
            for (Fly& fly : swarm.flies)
            {
                fly.secondsToTurn -= step;
                if (fly.secondsToTurn <= 0.0f)
                {
                    fly.secondsToTurn = flies.random.GetFloat(ShortestTurn, LongestTurn);
                    fly.goal = ChoosePlace(settings, flies.random);
                }

                // Pulled towards the goal, weaker over the last 20 cm so it hovers there instead of swinging round it.
                const glm::vec3 way = fly.goal - fly.offset;
                const float distance = glm::length(way);
                if (distance > 1e-4f)
                    fly.velocity += way / distance * (settings.pull * std::min(distance / 0.2f, 1.0f) * step);
                fly.velocity *= std::exp(-settings.drag * step);
                fly.offset += fly.velocity * step;
            }
    }

    void AddFlySprites(Flies& flies, const glm::mat4& viewMatrix, Renderer::SpriteBatch& batch)
    {
        // The axes of the camera in the world: the rows of the rotation of the view matrix.
        const glm::vec3 cameraRight(viewMatrix[0][0], viewMatrix[1][0], viewMatrix[2][0]);
        const glm::vec3 cameraUp(viewMatrix[0][1], viewMatrix[1][1], viewMatrix[2][1]);
        for (FlySwarm& swarm : flies.swarms)
            for (Fly& fly : swarm.flies)
            {
                // The way it flies on the screen; hovering or flying straight at the eyes: its head up.
                const float right = glm::dot(fly.velocity, cameraRight);
                const float up = glm::dot(fly.velocity, cameraUp);
                const float speed = std::hypot(right, up);
                const glm::vec3 head = speed > 0.05f ? (cameraRight * right + cameraUp * up) / speed : cameraUp;
                const glm::vec3 side = glm::cross(head, glm::cross(cameraRight, cameraUp));

                const Renderer::QuadPlace place{.center = swarm.body + fly.offset,
                                                .right = side * flies.settings.halfSize,
                                                .up = head * flies.settings.halfSize};
                batch.AddSolidQuad(place, fly.drawnPlace.value_or(place), glm::vec4(1.0f), flies.texture);
                fly.drawnPlace = place;
            }
    }

    void ClearFlies(Flies& flies)
    {
        flies.swarms.clear();
    }
}
