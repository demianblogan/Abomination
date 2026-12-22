#include "Gameplay/Effects/WindLitter.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Gameplay/Effects/Tumbling.h"
#include "Renderer/ModelRenderer.h"
#include "World/CollisionTrace.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

namespace Abomination::Gameplay
{
    namespace
    {
        // The ground is looked for from this far above the eyes to this far below that.
        constexpr float LookUp = 1.5f;
        constexpr float LookDown = 12.0f;

        // A piece lies this far over the ground, so it does not flicker with it.
        constexpr float RestHeight = 0.012f;

        // A gust lifts pieces only above this strength (see CalculateGust, 0.5..1): in a lull everything lies still.
        constexpr float LiftingGust = 0.75f;

        // How quickly a piece takes the speed of the air around it, and settles on the ground (the part per second).
        constexpr float AirGrip = 2.5f;
        constexpr float SettleRate = 14.0f;

        // Seconds between two looks of a flying piece for the sky ahead, and how many seconds ahead it looks.
        constexpr float LookInterval = 0.2f;
        constexpr float LookAheadTime = 0.6f;

        // Seconds a piece takes to come and to go.
        constexpr float FadeTime = 0.8f;

        // Tries to find a place for a new piece in one frame.
        constexpr int TriesPerFrame = 6;

        // Beyond the radius by this much a piece is forgotten; it has faded out by the radius already.
        constexpr float ForgetFactor = 1.1f;

        // Falling leaves may exceed the count by this many; then pieces on the ground go.
        constexpr std::size_t FallingReserve = 30;

        // Where the leaves come off a tree: this high over its foot, this far around it.
        constexpr float LowestBranch = 2.5f;
        constexpr float HighestBranch = 4.5f;
        constexpr float CrownRadius = 1.5f;

        glm::vec3 GetRandomDirection(Core::Random& random)
        {
            const float up = random.GetFloat(-1.0f, 1.0f);
            const float angle = random.GetFloat(0.0f, glm::two_pi<float>());
            const float level = std::sqrt(1.0f - up * up);
            return {std::cos(angle) * level, up, std::sin(angle) * level};
        }

        // The rotation of a piece lying on a surface, turned at random around its normal. The picture lies in the plane of
        // its x and y axes, so its z axis is turned to the normal.
        glm::quat GetRestRotation(const glm::vec3& normal, Core::Random& random)
        {
            return glm::angleAxis(random.GetFloat(0.0f, glm::two_pi<float>()), normal) *
                   glm::quat(glm::vec3(0.0f, 0.0f, 1.0f), normal);
        }

        LitterPiece MakePiece(WindLitter& litter, int kindCount)
        {
            Core::Random& random = litter.random;
            return {.spinAxis = GetRandomDirection(random),
                    .halfSize = random.GetFloat(litter.settings.smallestHalfSize, litter.settings.largestHalfSize),
                    .kind = static_cast<int>(random.GetIndex(static_cast<std::size_t>(kindCount)))};
        }

        // The nearest thing a point meets on its way, a wall or the water.
        World::TraceResult Trace(const WindGround& ground, const glm::vec3& start, const glm::vec3& end)
        {
            const World::TraceResult wall = World::TraceBox(World::CollisionWorld(ground.walls), glm::dvec3(start),
                                                            glm::dvec3(end), glm::dvec3(0.0));
            const World::TraceResult water = World::TraceBox(World::CollisionWorld(ground.water), glm::dvec3(start),
                                                             glm::dvec3(end), glm::dvec3(0.0));
            return !water.startsInSolid && water.fraction < wall.fraction ? water : wall;
        }

        // Tries to lay a piece down at a random place around the eyes.
        void TryAddLying(WindLitter& litter, const WindGround& ground, const glm::vec3& eyes, bool isFilling)
        {
            Core::Random& random = litter.random;
            // Even over the disc (see FogWisps.cpp).
            const float distance = litter.settings.radius * std::sqrt(random.GetFloat(0.0f, 1.0f));
            const float angle = random.GetFloat(0.0f, glm::two_pi<float>());
            const glm::vec3 above = eyes + glm::vec3(std::cos(angle) * distance, LookUp, std::sin(angle) * distance);

            const World::TraceResult down = Trace(ground, above, above - glm::vec3(0.0f, LookDown, 0.0f));
            if (down.startsInSolid || down.fraction >= 1.0 || down.hasHitSky || down.hitNormal.y < FloorNormalY)
                return;
            const glm::vec3 normal(down.hitNormal);
            const glm::vec3 position = glm::vec3(down.endPosition) + normal * RestHeight;
            if (!IsUnderSky(ground.walls, position + glm::vec3(0.0f, 0.1f, 0.0f)))
                return;

            LitterPiece piece = MakePiece(litter, WindLitter::KindCount);
            piece.position = position;
            piece.restRotation = GetRestRotation(normal, random);
            piece.rotation = piece.restRotation;
            piece.presence = isFilling ? 1.0f : 0.0f;
            litter.pieces.push_back(piece);
        }

        // A leaf comes off one of the trees near the eyes, if there is any.
        void DropLeaf(WindLitter& litter, const glm::vec3& eyes)
        {
            Core::Random& random = litter.random;
            std::vector<const glm::vec3*> near;
            for (const glm::vec3& tree : litter.trees)
            {
                if (glm::length(glm::vec2(tree.x - eyes.x, tree.z - eyes.z)) < litter.settings.radius)
                    near.push_back(&tree);
            }
            if (near.empty() || litter.pieces.size() >= static_cast<std::size_t>(litter.settings.count) + FallingReserve)
                return;

            LitterPiece piece = MakePiece(litter, WindLitter::LeafKindCount);
            piece.position = *near[random.GetIndex(near.size())] +
                             glm::vec3(random.GetFloat(-CrownRadius, CrownRadius),
                                       random.GetFloat(LowestBranch, HighestBranch),
                                       random.GetFloat(-CrownRadius, CrownRadius));
            piece.isFlying = true;
            piece.spinSpeed = random.GetFloat(1.5f, 5.0f);
            piece.rotation = glm::angleAxis(random.GetFloat(0.0f, glm::two_pi<float>()), GetRandomDirection(random));
            litter.pieces.push_back(piece);
        }

        // Whether the wind would soon carry a piece at position under a roof or into a wall.
        bool IsShelterAhead(const WindGround& ground, const glm::vec3& position, float windSpeed)
        {
            return !IsUnderSky(ground.walls, position + GetWindDirection() * (windSpeed * LookAheadTime));
        }

        // A gust takes a lying piece now and then: the stronger, the more often; not one it would carry straight under a
        // roof.
        void TryLift(LitterPiece& piece, WindLitter& litter, const WindGround& ground, float gust, float deltaTime)
        {
            const float strength = glm::max(gust - LiftingGust, 0.0f) / (1.0f - LiftingGust);
            Core::Random& random = litter.random;
            if (random.GetFloat(0.0f, 1.0f) >= litter.settings.liftRate * strength * strength * deltaTime ||
                IsShelterAhead(ground, piece.position + glm::vec3(0.0f, 0.1f, 0.0f), litter.settings.windSpeed))
                return;

            // Up and along, some only skipping over the ground, some thrown high.
            const float throwing = random.GetFloat(0.2f, 1.0f);
            piece.velocity = GetWindDirection() * (litter.settings.windSpeed * gust * random.GetFloat(0.3f, 0.7f)) +
                             glm::vec3(0.0f, 0.8f + 2.6f * throwing * throwing, 0.0f);
            piece.position.y += RestHeight;
            piece.spinAxis = GetRandomDirection(random);
            piece.spinSpeed = random.GetFloat(4.0f, 14.0f);
            piece.isFlying = true;
            piece.isSheltered = false;
            piece.secondsToLook = 0.0f;
        }

        void Fly(LitterPiece& piece, WindLitter& litter, const WindGround& ground, float gust, float windTime,
                 float deltaTime)
        {
            piece.secondsToLook -= deltaTime;
            if (piece.secondsToLook <= 0.0f)
            {
                piece.secondsToLook = LookInterval;
                piece.isSheltered = IsShelterAhead(ground, piece.position, litter.settings.windSpeed);
            }

            // The air: along the wind with the gust, up and down and aside in eddies a few meters wide, and the piece sinks
            // through it. It takes over the speed of the air little by little.
            const glm::vec3 wind = GetWindDirection();
            const float across = std::sin(piece.position.x * 0.9f + windTime * 2.1f + static_cast<float>(piece.kind));
            const float upwards = std::sin(piece.position.z * 1.1f + piece.position.x * 0.7f + windTime * 1.7f);
            glm::vec3 air(0.0f, -litter.settings.sinkSpeed, 0.0f);
            if (!piece.isSheltered)
            {
                air += wind * (litter.settings.windSpeed * gust * gust) + glm::vec3(-wind.z, 0.0f, wind.x) * (0.8f * across);
                air.y += upwards * gust * 0.9f;
            }
            const float grip = piece.isSheltered ? AirGrip * 3.0f : AirGrip;
            piece.velocity = glm::mix(air, piece.velocity, std::exp(-grip * deltaTime));

            const World::TraceResult step = Trace(ground, piece.position, piece.position + piece.velocity * deltaTime);
            piece.position = glm::vec3(step.endPosition);
            piece.rotation = glm::normalize(glm::angleAxis(piece.spinSpeed * deltaTime, piece.spinAxis) * piece.rotation);
            if (step.isStuck || step.hasHitSky)
            {
                piece.isLeaving = true;
                return;
            }
            if (step.fraction >= 1.0)
                return;

            const glm::vec3 normal(step.hitNormal);
            if (normal.y < FloorNormalY)
            {
                // A wall: it slides down along it.
                piece.velocity -= normal * glm::min(glm::dot(piece.velocity, normal), 0.0f);
                piece.position += normal * RestHeight;
                return;
            }
            piece.isFlying = false;
            piece.velocity = glm::vec3(0.0f);
            piece.position += normal * RestHeight;
            piece.restRotation = GetRestRotation(normal, litter.random);
        }
    }

    std::vector<glm::vec3> CollectTrees(const entt::registry& registry, const Renderer::ModelStore& models)
    {
        std::vector<glm::vec3> trees;
        for (const auto [entity, model, transform] :
             registry.view<const Renderer::ModelRenderer, const Core::Transform>().each())
        {
            const std::string* path = models.GetPath(model.model);
            if (path != nullptr && path->find("Tree") != std::string::npos)
                trees.push_back(transform.position);
        }
        return trees;
    }

    void UpdateWindLitter(WindLitter& litter, const WindGround& ground, const glm::vec3& eyes, float windTime,
                          float deltaTime)
    {
        PROFILE_ZONE();

        const WindLitterSettings& settings = litter.settings;
        for (LitterPiece& piece : litter.pieces)
        {
            const float gust = CalculateGust(piece.position, windTime);
            if (piece.isFlying)
                Fly(piece, litter, ground, gust, windTime, deltaTime);
            else
            {
                piece.rotation = glm::slerp(piece.rotation, piece.restRotation, 1.0f - std::exp(-SettleRate * deltaTime));
                TryLift(piece, litter, ground, gust, deltaTime);
            }
            const float fadeStep = deltaTime / FadeTime;
            piece.presence = glm::clamp(piece.presence + (piece.isLeaving ? -fadeStep : fadeStep), 0.0f, 1.0f);
        }

        // Gone: faded out, or left behind by the eyes.
        const float forgetDistance = settings.radius * ForgetFactor;
        std::erase_if(litter.pieces, [&](const LitterPiece& piece)
        {
            const glm::vec2 away(piece.position.x - eyes.x, piece.position.z - eyes.z);
            return (piece.isLeaving && piece.presence <= 0.0f) || glm::dot(away, away) > forgetDistance * forgetDistance;
        });

        // More than wanted (leaves fell): one lying piece at a time goes, the one longest there.
        const auto count = static_cast<std::size_t>(std::max(settings.count, 0));
        if (litter.pieces.size() > count + FallingReserve)
            litter.pieces.resize(count + FallingReserve);
        if (litter.pieces.size() > count && std::ranges::none_of(litter.pieces, &LitterPiece::isLeaving))
        {
            if (const auto oldest = std::ranges::find(litter.pieces, false, &LitterPiece::isFlying);
                oldest != litter.pieces.end())
                oldest->isLeaving = true;
        }

        const int tries = litter.isFillingDue ? settings.count * TriesPerFrame : TriesPerFrame;
        for (int attempt = 0; attempt < tries && litter.pieces.size() < count; ++attempt)
            TryAddLying(litter, ground, eyes, litter.isFillingDue);
        litter.isFillingDue = false;

        // More leaves come off in a gust.
        const float gustAtEyes = CalculateGust(eyes, windTime);
        litter.fallsDue += settings.fallRate * gustAtEyes * gustAtEyes * deltaTime;
        for (; litter.fallsDue >= 1.0f; litter.fallsDue -= 1.0f)
            DropLeaf(litter, eyes);
    }

    void AddLitterSprites(WindLitter& litter, const glm::vec3& cameraPosition, Renderer::SpriteBatch& batch)
    {
        constexpr float KindWidth = 1.0f / WindLitter::KindCount;
        for (LitterPiece& piece : litter.pieces)
        {
            const float distance = glm::length(piece.position - cameraPosition);
            const float atEdge =
                1.0f - glm::smoothstep(litter.settings.radius * 0.75f, litter.settings.radius, distance);

            // Solid, so it cannot fade: it grows and shrinks instead, unseen on something so small.
            const float halfSize = piece.halfSize * piece.presence * atEdge;
            const Renderer::QuadPlace place{.center = piece.position,
                                            .right = piece.rotation * glm::vec3(halfSize, 0.0f, 0.0f),
                                            .up = piece.rotation * glm::vec3(0.0f, halfSize, 0.0f)};
            const Renderer::QuadPlace previousPlace = piece.drawnPlace.value_or(place);
            piece.drawnPlace = place;
            if (halfSize < 0.002f)
                continue;

            const float left = static_cast<float>(piece.kind) * KindWidth;
            batch.AddSolidQuad(place, previousPlace, glm::vec4(glm::vec3(litter.settings.brightness), 1.0f),
                               litter.texture, {left, 0.0f}, {left + KindWidth, 1.0f});
        }
    }

    void ClearWindLitter(WindLitter& litter)
    {
        litter.pieces.clear();
        litter.trees.clear();
        litter.fallsDue = 0.0f;
        litter.isFillingDue = true;
    }
}
