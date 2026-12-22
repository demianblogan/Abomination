#include "Gameplay/Effects/Crows.h"

#include "Core/Profiling/ProfileZone.h"
#include "World/CollisionTrace.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>

namespace Abomination::Gameplay
{
    namespace
    {
        constexpr glm::vec3 Up{0.0f, 1.0f, 0.0f};

        // How often a crow looks for a roof in its way, how many seconds ahead, and how fast it climbs over it and comes
        // down again (meters per second).
        constexpr float LookInterval = 0.25f;
        constexpr float LookAheadTime = 2.5f;
        constexpr float ClimbSpeed = 6.0f;
        constexpr float SinkSpeed = 1.0f;

        // How far a gust pushes the crows of the flock along the wind (meters), and what pulls everything down: the faster
        // and the tighter a turn, the more a crow leans into it.
        constexpr float GustPush = 8.0f;
        constexpr float Gravity = 9.8f;

        // The ones that pass: how fast they can turn (radians per second), how far they sway off their way (radians) and up
        // and down (meters), how near a goal is near enough, and how long one flies at most (seconds).
        constexpr float TurnRate = 0.55f;
        constexpr float SwayAngle = 0.55f;
        constexpr float SwayHeight = 2.5f;
        constexpr float GoalRadius = 14.0f;
        constexpr float LongestFlight = 70.0f;

        // The part of them that fly by the highest building.
        constexpr float DetourShare = 0.35f;

        // Seconds a crow that is seen takes to grow out of a dot, or to shrink into one.
        constexpr float FadeTime = 3.0f;

        // Tries to find a way across the sky for a new group.
        constexpr int WayTries = 16;

        // The angles of the wings (radians): spread still, a little up; and beating, the inner part and the outer one,
        // which follows it late, bent by the air.
        constexpr float GlideAngle = 0.16f;
        constexpr float InnerStroke = 0.75f;
        constexpr float OuterStroke = 0.6f;
        constexpr float OuterDelay = 1.1f;

        // The texture (see Tools/TextureGenerator/CrowTextures.cs): three squares of 32 texels, the wing bending 14 texels
        // from its root, which lies 2 texels from the middle of the body; a square is as long as the body, half a meter.
        constexpr float BodyLength = 0.52f;
        constexpr float Texel = BodyLength / 32.0f;
        constexpr float InnerTexels = 14.0f;
        constexpr float OuterTexels = 18.0f;

        // Texture coordinates of the six quads: the left and the right edge, as parts of the whole width.
        constexpr float Square = 1.0f / 3.0f;
        constexpr float Bend = 2.0f * Square + Square * InnerTexels / 32.0f;
        constexpr std::array<glm::vec2, Crow::QuadCount> TexCoords{
            glm::vec2(0.0f, Square), glm::vec2(Square, 2.0f * Square), glm::vec2(2.0f * Square, Bend), glm::vec2(Bend, 1.0f),
            glm::vec2(2.0f * Square, Bend), glm::vec2(Bend, 1.0f)};

        Crow MakeCrow(Crows& crows)
        {
            const CrowSettings& settings = crows.settings;
            Core::Random& random = crows.random;
            return {.angle = random.GetFloat(0.0f, glm::two_pi<float>()),
                    .circle = random.GetFloat(settings.smallestCircle, settings.largestCircle),
                    .height = random.GetFloat(settings.lowestHeight, settings.highestHeight),
                    // Most of them the same way round, as a flock does.
                    .turning = random.GetFloat(0.0f, 1.0f) < 0.8f ? 1.0f : -1.0f,
                    .haste = random.GetFloat(0.85f, 1.2f),
                    .stroke = random.GetFloat(0.0f, glm::two_pi<float>()),
                    .secondsToChange = random.GetFloat(0.5f, 4.0f)};
        }

        // The angle between the directions a and b on the ground, -pi..pi.
        float CalculateTurn(float from, float to)
        {
            return std::remainder(to - from, glm::two_pi<float>());
        }

        // Whether the player could see something at place: in front of the eyes (wider than the picture is, corners
        // included) and nothing between.
        bool CanSee(const World::BrushSet& walls, const glm::vec3& eyes, const glm::vec3& look, const glm::vec3& place)
        {
            constexpr float CosineOfView = 0.42f; // 65 degrees to each side.
            if (glm::dot(glm::normalize(place - eyes), look) < CosineOfView)
                return false;
            return World::TraceBox(World::CollisionWorld(walls), glm::dvec3(eyes), glm::dvec3(place), glm::dvec3(0.0))
                       .fraction >= 1.0;
        }

        // Whether a place is in the open air of the level: under its sky, not beyond it and not inside a building.
        bool IsInTheAir(const World::BrushSet& walls, const glm::vec3& place)
        {
            constexpr double AboveEverything = 500.0;
            return walls.brushes.empty() ||
                   World::TraceBox(World::CollisionWorld(walls), glm::dvec3(place),
                                   glm::dvec3(place) + glm::dvec3(0.0, AboveEverything, 0.0), glm::dvec3(0.0))
                       .hasHitSky;
        }

        // The place so far from the eyes along a direction, nearer if the sky of the level ends before that; none if there
        // is no air there at all.
        std::optional<glm::vec3> FindEndOfWay(const World::BrushSet& walls, const glm::vec3& eyes, float direction,
                                              float height, float distance)
        {
            for (const float part : {1.0f, 0.8f, 0.6f})
            {
                const glm::vec3 place =
                    eyes + glm::vec3(std::cos(direction), 0.0f, std::sin(direction)) * (distance * part) + Up * height;
                if (IsInTheAir(walls, place))
                    return place;
            }
            return std::nullopt;
        }

        // A group of crows sets out across the sky. Of several ways found at random the best is taken: one that begins
        // where the player does not see it, and most often leads through the picture.
        void SendGroup(Crows& crows, const World::BrushSet& walls, const glm::vec3& eyes, const glm::vec3& look)
        {
            const CrowSettings& settings = crows.settings;
            Core::Random& random = crows.random;
            const float height = random.GetFloat(settings.passingLowestHeight, settings.passingHighestHeight);
            const float lookYaw = std::atan2(look.z, look.x);
            const float inViewWeight = random.GetFloat(0.0f, 1.0f) < 0.75f ? 1.0f : 0.0f;

            std::optional<std::array<glm::vec3, 2>> best;
            float bestScore = 0.0f;
            for (int attempt = 0; attempt < WayTries; ++attempt)
            {
                // From one side of the circle around the eyes to the other, not through its middle: the way passes the
                // player at a distance of sin(bend / 2) of the radius.
                const float start = random.GetFloat(0.0f, glm::two_pi<float>());
                const float side = random.GetFloat(0.0f, 1.0f) < 0.5f ? 1.0f : -1.0f;
                const float across = (glm::pi<float>() - random.GetFloat(0.6f, 1.4f)) * side;
                const auto from = FindEndOfWay(walls, eyes, start, height, settings.passingDistance);
                const auto to = FindEndOfWay(walls, eyes, start + across, height, settings.passingDistance);
                if (!from.has_value() || !to.has_value())
                    continue;
                const float score = (CanSee(walls, eyes, look, *from) ? 0.0f : 3.0f) +
                                    inViewWeight * std::cos(CalculateTurn(lookYaw, start + across * 0.5f));
                if (!best.has_value() || score > bestScore)
                {
                    best = {*from, *to};
                    bestScore = score;
                }
            }
            if (!best.has_value())
                return;

            const auto [from, to] = *best;
            const glm::vec3 way = glm::normalize(to - from);
            const glm::vec3 aside(-way.z, 0.0f, way.x);
            std::optional<glm::vec3> detour;
            if (crows.middle.has_value() && random.GetFloat(0.0f, 1.0f) < DetourShare)
                detour = *crows.middle + aside * random.GetFloat(-20.0f, 20.0f);

            const glm::vec3 waves(random.GetFloat(0.0f, glm::two_pi<float>()), random.GetFloat(0.0f, glm::two_pi<float>()),
                                  random.GetFloat(0.0f, glm::two_pi<float>()));
            const auto largestGroup = static_cast<std::size_t>(std::max(settings.largestGroup, 1));
            const int count = 1 + static_cast<int>(random.GetIndex(largestGroup));
            for (int index = 0; index < count; ++index)
            {
                // Together, but not in line: each a few meters behind and beside the one before, its waves a little off.
                const float place = static_cast<float>(index);
                PassingCrow passing{.crow = MakeCrow(crows), .goal = to, .detour = detour};
                passing.crow.haste = random.GetFloat(0.94f, 1.06f);
                passing.crow.presence = 0.0f;
                passing.crow.position = from - way * (place * random.GetFloat(3.0f, 6.0f)) +
                                        aside * random.GetFloat(-4.0f, 4.0f) * place;
                passing.yaw = std::atan2(way.z, way.x);
                passing.height = from.y + random.GetFloat(-1.5f, 1.5f) * place;
                passing.waves = waves + glm::vec3(random.GetFloat(-0.4f, 0.4f), random.GetFloat(-0.4f, 0.4f),
                                                  random.GetFloat(-1.0f, 1.0f)) * place;
                crows.passing.push_back(passing);
            }
        }

        void BeatWings(Crow& crow, Crows& crows, float deltaTime)
        {
            // A few seconds of strokes, then a glide.
            crow.secondsToChange -= deltaTime;
            if (crow.secondsToChange <= 0.0f)
            {
                crow.isBeating = !crow.isBeating;
                crow.secondsToChange =
                    crow.isBeating ? crows.random.GetFloat(2.0f, 5.0f) : crows.random.GetFloat(1.2f, 3.5f);
            }
            // Climbing takes strokes.
            const bool beats = crow.isBeating || crow.isBlocked;
            crow.beating = glm::mix(beats ? 1.0f : 0.0f, crow.beating, std::exp(-4.0f * deltaTime));
            crow.stroke = std::fmod(crow.stroke + glm::two_pi<float>() * crows.settings.strokeRate * crow.haste * deltaTime,
                                    glm::two_pi<float>());
        }

        // Something in the way: up, as long as it is there, then slowly down to its height again.
        void ClimbOverRoofs(Crow& crow, const World::BrushSet& walls, float speed, float deltaTime)
        {
            crow.secondsToLook -= deltaTime;
            if (crow.secondsToLook <= 0.0f)
            {
                crow.secondsToLook = LookInterval;
                const World::TraceResult ahead = World::TraceBox(
                    World::CollisionWorld(walls), glm::dvec3(crow.position),
                    glm::dvec3(crow.position + crow.forward * (speed * LookAheadTime)), glm::dvec3(0.0));
                crow.isBlocked = ahead.startsInSolid || (ahead.fraction < 1.0 && !ahead.hasHitSky);
            }
            crow.climb = std::max(crow.climb + (crow.isBlocked ? ClimbSpeed : -SinkSpeed) * deltaTime, 0.0f);
        }

        void FlyPast(PassingCrow& passing, Crows& crows, const World::BrushSet& walls, const glm::vec3& eyes,
                     const glm::vec3& look, float deltaTime)
        {
            Crow& crow = passing.crow;
            BeatWings(crow, crows, deltaTime);
            passing.age += deltaTime;

            const glm::vec3 target = passing.detour.value_or(passing.goal);
            const glm::vec2 way(target.x - crow.position.x, target.z - crow.position.z);
            if (glm::length(way) < GoalRadius)
            {
                if (passing.detour.has_value())
                    passing.detour.reset();
                else
                    passing.isLeaving = true;
            }
            passing.isLeaving |= passing.age > LongestFlight;

            // Towards the target, swaying aside in two waves of different lengths, which never repeat the same way: long
            // bends, not a straight line. It turns as fast as a bird can, and leans as the turn asks for.
            const float speed = crows.settings.passingSpeed * crow.haste;
            const float sway = SwayAngle * (0.6f * std::sin(passing.age * 0.37f + passing.waves.x) +
                                            0.4f * std::sin(passing.age * 0.83f + passing.waves.y));
            const float turn = CalculateTurn(passing.yaw, std::atan2(way.y, way.x) + sway);
            const float turnRate = glm::clamp(turn * 0.8f, -TurnRate, TurnRate);
            passing.yaw += turnRate * deltaTime;
            crow.lean = glm::mix(std::atan(speed * turnRate / Gravity), crow.lean, std::exp(-2.5f * deltaTime));
            ClimbOverRoofs(crow, walls, speed, deltaTime);

            const float rise = SwayHeight * std::sin(passing.age * 0.5f + passing.waves.z);
            const float targetHeight = passing.height + rise + crow.climb;
            const float verticalSpeed = glm::clamp((targetHeight - crow.position.y) * 1.5f, -3.0f, ClimbSpeed);
            const glm::vec3 velocity(std::cos(passing.yaw) * speed, verticalSpeed, std::sin(passing.yaw) * speed);
            crow.position += velocity * deltaTime;
            crow.forward = glm::normalize(velocity);

            // Unseen it comes and goes at once; in sight, far away, as a dot in the haze.
            const float fade = CanSee(walls, eyes, look, crow.position) ? deltaTime / FadeTime : 1.0f;
            crow.presence = glm::clamp(crow.presence + (passing.isLeaving ? -fade : fade), 0.0f, 1.0f);
        }

        // Sends the ones that pass on their way, flies them and forgets the ones that are gone.
        void UpdatePassing(Crows& crows, const World::BrushSet& walls, const glm::vec3& eyes, const glm::vec3& look,
                           float deltaTime)
        {
            crows.secondsToPass -= deltaTime;
            if (crows.secondsToPass <= 0.0f)
            {
                crows.secondsToPass = crows.random.GetFloat(crows.settings.shortestPause, crows.settings.longestPause);
                if (crows.settings.largestGroup > 0)
                    SendGroup(crows, walls, eyes, look);
            }
            for (PassingCrow& passing : crows.passing)
                FlyPast(passing, crows, walls, eyes, look, deltaTime);
            std::erase_if(crows.passing, [](const PassingCrow& passing)
            {
                return passing.isLeaving && passing.crow.presence <= 0.0f;
            });
        }
    }

    std::optional<glm::vec3> FindHighestPlace(const World::BrushSet& walls)
    {
        const World::CollisionBrush* highest = nullptr;
        for (const World::CollisionBrush& brush : walls.brushes)
        {
            if (brush.isSkyFace.empty() && (highest == nullptr || brush.bounds.maximum.y > highest->bounds.maximum.y))
                highest = &brush;
        }
        if (highest == nullptr)
            return std::nullopt;
        const glm::vec3 middle((highest->bounds.minimum + highest->bounds.maximum) * 0.5);
        return glm::vec3(middle.x, static_cast<float>(highest->bounds.maximum.y), middle.z);
    }

    void UpdateCrows(Crows& crows, const World::BrushSet& walls, const glm::vec3& eyes, const glm::vec3& look,
                     float windTime, float deltaTime)
    {
        PROFILE_ZONE();

        // Once for a level: its walls do not change. Without any building the crows circle over the eyes. The ones that pass
        // are flown ahead, so some are on their way already: their ways begin far off, and the sky was empty at first.
        if (!crows.middle.has_value())
        {
            crows.middle = FindHighestPlace(walls).value_or(eyes + Up * crows.settings.passingHighestHeight);
            constexpr float AheadTime = 20.0f;
            constexpr float AheadStep = 0.05f;
            for (float time = 0.0f; time < AheadTime; time += AheadStep)
                UpdatePassing(crows, walls, eyes, look, AheadStep);
        }
        const auto count = static_cast<std::size_t>(std::max(crows.settings.count, 0));
        if (crows.flock.size() > count)
            crows.flock.resize(count);
        while (crows.flock.size() < count)
            crows.flock.push_back(MakeCrow(crows));

        for (Crow& crow : crows.flock)
        {
            BeatWings(crow, crows, deltaTime);

            const float speed = crows.settings.speed * crow.haste;
            crow.angle = std::fmod(crow.angle + crow.turning * speed / crow.circle * deltaTime, glm::two_pi<float>());
            const glm::vec3 outwards(std::cos(crow.angle), 0.0f, std::sin(crow.angle));

            // The forward direction is the way along the circle: its derivative by the angle.
            crow.forward = glm::vec3(-outwards.z, 0.0f, outwards.x) * crow.turning;

            // To its right when it goes round to the right (angles grow from x to z, clockwise seen from above).
            crow.lean = std::atan(speed * speed / (crow.circle * Gravity)) * crow.turning;
            ClimbOverRoofs(crow, walls, speed, deltaTime);

            // The gust pushes it aside and lets it come back: a slow wave, so it sways and does not jump.
            const glm::vec3 place = *crows.middle + outwards * crow.circle;
            crow.position = place + Up * (crow.height + crow.climb) +
                            GetWindDirection() * (GustPush * (CalculateGust(place, windTime) - 0.75f));
        }

        UpdatePassing(crows, walls, eyes, look, deltaTime);
    }

    std::array<Renderer::QuadPlace, Crow::QuadCount> CalculateCrowQuads(const Crow& crow, float size)
    {
        // Its right side: level, then turned down by the lean.
        const glm::vec3 level = glm::normalize(glm::cross(crow.forward, Up));
        const glm::vec3 right = level * std::cos(crow.lean) - glm::cross(level, crow.forward) * std::sin(crow.lean);
        const glm::vec3 up = glm::cross(right, crow.forward);

        const float texel = Texel * size;
        const float half = 16.0f * texel;
        const float inner = GlideAngle * (1.0f - crow.beating) + InnerStroke * crow.beating * std::sin(crow.stroke);
        const float outer = inner + OuterStroke * crow.beating * std::sin(crow.stroke - OuterDelay);

        std::array<Renderer::QuadPlace, Crow::QuadCount> quads{};
        quads[0] = {.center = crow.position, .right = right * half, .up = crow.forward * half};
        quads[1] = {.center = crow.position, .right = crow.forward * half, .up = up * half};
        for (int wing = 0; wing < 2; ++wing)
        {
            // Out from the body along the wing, first at the angle of the inner part, then at that of the outer one. The
            // front edge of the wing is 9 texels under the top of its square: moved back a little it sits at the shoulders.
            const glm::vec3 side = wing == 0 ? right : -right;
            const glm::vec3 alongInner = side * std::cos(inner) + up * std::sin(inner);
            const glm::vec3 alongOuter = side * std::cos(outer) + up * std::sin(outer);
            const glm::vec3 root = crow.position + side * (2.0f * texel) - crow.forward * (3.0f * texel);
            const glm::vec3 bend = root + alongInner * (InnerTexels * texel);
            const std::size_t first = 2 + 2 * static_cast<std::size_t>(wing);
            quads[first] = {.center = root + alongInner * (InnerTexels * 0.5f * texel),
                            .right = alongInner * (InnerTexels * 0.5f * texel), .up = crow.forward * half};
            quads[first + 1] = {.center = bend + alongOuter * (OuterTexels * 0.5f * texel),
                                .right = alongOuter * (OuterTexels * 0.5f * texel), .up = crow.forward * half};
        }
        return quads;
    }

    void AddCrowSprites(Crows& crows, Renderer::SpriteBatch& batch)
    {
        const auto add = [&](Crow& crow)
        {
            const auto places = CalculateCrowQuads(crow, crows.settings.size * crow.presence);
            const auto previousPlaces = crow.drawnPlaces.value_or(places);
            crow.drawnPlaces = places;
            for (std::size_t index = 0; index < places.size(); ++index)
                batch.AddSolidQuad(places[index], previousPlaces[index], glm::vec4(1.0f), crows.texture,
                                   {TexCoords[index].x, 0.0f}, {TexCoords[index].y, 1.0f});
        };
        for (Crow& crow : crows.flock)
            add(crow);
        for (PassingCrow& passing : crows.passing)
        {
            if (passing.crow.presence > 0.0f)
                add(passing.crow);
        }
    }

    void ClearCrows(Crows& crows)
    {
        crows.flock.clear();
        crows.passing.clear();
        crows.middle.reset();
    }
}
