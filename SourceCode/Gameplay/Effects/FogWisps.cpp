#include "Gameplay/Effects/FogWisps.h"

#include "Core/Profiling/ProfileZone.h"
#include "Gameplay/Effects/Wind.h"
#include "World/CollisionTrace.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <functional>

namespace Abomination::Gameplay
{
    namespace
    {
        // The ground is looked for from this far above a place to this far below it (meters): a wisp climbs a bank or
        // goes down to the lake, but does not jump onto a roof.
        constexpr float LookUp = 1.5f;
        constexpr float LookDown = 12.0f;

        // How much of its reach to the sides a wisp needs free of walls all around: its edges are thin, so not all of it.
        constexpr float FreeWidth = 0.7f;

        // The box that needs to be free stands this high over the ground (the grass and the stones under it do not
        // matter) and is this high (half).
        constexpr float FreeBoxHeight = 0.7f;
        constexpr float FreeBoxHalfHeight = 0.2f;

        // Seconds between two looks of a wisp at the ground ahead.
        constexpr float LookInterval = 0.5f;

        // A wisp is longer one way than the other: its short side at least this much of the long one.
        constexpr float NarrowestShape = 0.55f;

        // How fast the foot follows the ground (the part of the way per second).
        constexpr float GroundFollowRate = 1.5f;

        // Tries to find a place for a new wisp in one frame, so a narrow yard with few free places costs little.
        constexpr int TriesPerFrame = 3;

        // Beyond the radius by this much a wisp is forgotten; it has faded out by the radius already.
        constexpr float ForgetFactor = 1.1f;

        // The patterns of the noise are numbered 0 to this in both directions.
        constexpr float PatternCount = 32.0f;

        // How high the first thing under point is, or nothing if there is none within LookDown.
        std::optional<float> FindHeightBelow(const World::BrushSet& brushes, const glm::vec3& point)
        {
            const glm::dvec3 start(point);
            const World::TraceResult down = World::TraceBox(
                World::CollisionWorld(brushes), start, start - glm::dvec3(0.0, LookDown, 0.0), glm::dvec3(0.0));
            if (down.startsInSolid || down.fraction >= 1.0 || down.hasHitSky)
                return std::nullopt;
            return static_cast<float>(down.endPosition.y);
        }

        // Whether the wind has a free way for the wisp until the next look and until it could fade out after it: the
        // place where it will be then is as good as the one it is at. Also learns the height of the ground there.
        bool LookAhead(FogWisp& wisp, const WispGround& ground, const FogWispSettings& settings)
        {
            const glm::vec3 way = GetWindDirection() * (settings.speed * (settings.fadeTime + LookInterval));
            const std::optional<glm::vec3> ahead =
                FindWispPlace(ground, wisp.foot + way, std::max(wisp.reach.x, wisp.reach.z));
            if (!ahead.has_value())
                return false;

            // Between here and there the ground is taken as a straight slope.
            wisp.groundHeight = glm::mix(wisp.foot.y, ahead->y, 0.5f);
            return true;
        }

        // Tries to make a wisp at a random place around the eyes. None where the wind would carry it straight into a
        // wall or under a roof. A wisp that fills the place at the start is somewhere in the middle of its life already.
        void TryAddWisp(FogWisps& fogWisps, const WispGround& ground, const glm::vec3& eyes, bool isFilling)
        {
            const FogWispSettings& settings = fogWisps.settings;
            Core::Random& random = fogWisps.random;

            // Even over the disc: a ring twice as far is twice as long, so the square root of an even number.
            const float distance = settings.radius * std::sqrt(random.GetFloat(0.0f, 1.0f));
            const float angle = random.GetFloat(0.0f, glm::two_pi<float>());
            const glm::vec3 place = eyes + glm::vec3(std::cos(angle), 0.0f, std::sin(angle)) * distance;
            const glm::vec2 reach = glm::mix(settings.smallestReach, settings.largestReach, random.GetFloat(0.0f, 1.0f));

            const std::optional<glm::vec3> foot = FindWispPlace(ground, place, reach.x);
            if (!foot.has_value())
                return;

            FogWisp wisp{.foot = *foot,
                         .reach = {reach.x, reach.y, reach.x * random.GetFloat(NarrowestShape, 1.0f)},
                         .turn = random.GetFloat(0.0f, glm::pi<float>()),
                         .lifetime = random.GetFloat(settings.shortestLife, settings.longestLife),
                         .groundHeight = foot->y,
                         .secondsToLook = random.GetFloat(0.0f, LookInterval),
                         .pattern = {std::floor(random.GetFloat(0.0f, PatternCount)),
                                     std::floor(random.GetFloat(0.0f, PatternCount))}};
            if (!LookAhead(wisp, ground, settings))
                return;
            if (isFilling)
            {
                wisp.age = wisp.lifetime * random.GetFloat(0.0f, 0.8f);
                wisp.presence = 1.0f;
            }
            fogWisps.wisps.push_back(wisp);
        }
    }

    std::optional<glm::vec3> FindWispPlace(const WispGround& ground, const glm::vec3& place, float reach)
    {
        // The higher of the ground and the water: over the lake the wisps creep on its surface, not on its bed.
        const glm::vec3 above = place + glm::vec3(0.0f, LookUp, 0.0f);
        const std::optional<float> floor = FindHeightBelow(ground.walls, above);
        if (!floor.has_value())
            return std::nullopt;
        const float height = std::max(*floor, FindHeightBelow(ground.water, above).value_or(*floor));

        const glm::vec3 foot(place.x, height, place.z);
        if (!IsUnderSky(ground.walls, foot + glm::vec3(0.0f, FreeBoxHeight, 0.0f)))
            return std::nullopt;

        // Room for it: a flat box as wide as the wisp, standing still. A trace over a hair of a way tells whether it
        // starts inside a wall.
        const glm::dvec3 middle(foot + glm::vec3(0.0f, FreeBoxHeight, 0.0f));
        const double halfWidth = reach * FreeWidth;
        const World::TraceResult room =
            World::TraceBox(World::CollisionWorld(ground.walls), middle, middle + glm::dvec3(0.0, 0.01, 0.0),
                            glm::dvec3(halfWidth, FreeBoxHalfHeight, halfWidth));
        if (room.startsInSolid)
            return std::nullopt;
        return foot;
    }

    void UpdateFogWisps(FogWisps& fogWisps, const WispGround& ground, const glm::vec3& eyes, float windTime,
                        float deltaTime)
    {
        PROFILE_ZONE();

        const FogWispSettings& settings = fogWisps.settings;
        const glm::vec3 wind = GetWindDirection() * settings.speed;
        const float fadeStep = deltaTime / std::max(settings.fadeTime, 0.01f);
        for (FogWisp& wisp : fogWisps.wisps)
        {
            wisp.age += deltaTime;
            wisp.foot += wind * (CalculateGust(wisp.foot, windTime) * deltaTime);
            wisp.foot.y = glm::mix(wisp.foot.y, wisp.groundHeight, 1.0f - std::exp(-GroundFollowRate * deltaTime));

            wisp.secondsToLook -= deltaTime;
            if (wisp.secondsToLook <= 0.0f && !wisp.isLeaving)
            {
                wisp.secondsToLook = LookInterval;
                wisp.isLeaving = wisp.age >= wisp.lifetime || !LookAhead(wisp, ground, settings);
            }
            wisp.presence = glm::clamp(wisp.presence + (wisp.isLeaving ? -fadeStep : fadeStep), 0.0f, 1.0f);
        }

        // Gone: faded out, or left far behind by the eyes.
        const float forgetDistance = settings.radius * ForgetFactor;
        std::erase_if(fogWisps.wisps, [&](const FogWisp& wisp)
        {
            const glm::vec2 away(wisp.foot.x - eyes.x, wisp.foot.z - eyes.z);
            return (wisp.isLeaving && wisp.presence <= 0.0f) || glm::dot(away, away) > forgetDistance * forgetDistance;
        });

        // Fewer asked for in the window: the last ones go.
        const auto count = static_cast<std::size_t>(std::max(settings.count, 0));
        if (fogWisps.wisps.size() > count)
            fogWisps.wisps.resize(count);

        const int tries = fogWisps.isFillingDue ? settings.count * TriesPerFrame : TriesPerFrame;
        for (int attempt = 0; attempt < tries && fogWisps.wisps.size() < count; ++attempt)
            TryAddWisp(fogWisps, ground, eyes, fogWisps.isFillingDue);
        fogWisps.isFillingDue = false;
    }

    void CollectFogWispVolumes(const FogWisps& fogWisps, const glm::vec3& cameraPosition,
                               std::vector<Renderer::FogWispVolume>& volumes)
    {
        const FogWispSettings& settings = fogWisps.settings;

        // The fog a look meets all the way through the middle of a ball of radius 1 that thins out as (1 - r^2)^2 (see
        // FogWisp.frag) is 16/15 of the fog at its middle; the lumps of the noise leave about half of it.
        constexpr float FogThroughMiddle = 16.0f / 15.0f * 0.5f;
        const float wantedFog = -std::log(1.0f - glm::clamp(settings.opacity, 0.0f, 0.98f)) / FogThroughMiddle;

        volumes.clear();
        for (const FogWisp& wisp : fogWisps.wisps)
        {
            // Thin at the edge of the circle the wisps live in, so none appears or goes at once as the eyes move.
            const float distance = glm::length(glm::vec2(cameraPosition.x - wisp.foot.x, cameraPosition.z - wisp.foot.z));
            const float share =
                wisp.presence * (1.0f - glm::smoothstep(settings.radius * 0.7f, settings.radius, distance));
            if (share < 0.01f)
                continue;

            // Seen through a wide wisp there is no more fog than through a narrow one: it is thinner by as much.
            const float middleReach = std::sqrt(wisp.reach.x * wisp.reach.z);
            volumes.push_back({.footAndHeight = glm::vec4(wisp.foot, wisp.reach.y),
                               .reachAndTurn = {wisp.reach.x, wisp.reach.z, std::cos(wisp.turn), std::sin(wisp.turn)},
                               .patternAndDensity = {wisp.pattern, wantedFog / middleReach * share, 0.0f}});
        }

        std::ranges::sort(volumes, std::ranges::greater{}, [&](const Renderer::FogWispVolume& volume)
        {
            const glm::vec3 away = glm::vec3(volume.footAndHeight) - cameraPosition;
            return glm::dot(away, away);
        });
    }

    void ClearFogWisps(FogWisps& fogWisps)
    {
        fogWisps.wisps.clear();
        fogWisps.isFillingDue = true;
    }
}
