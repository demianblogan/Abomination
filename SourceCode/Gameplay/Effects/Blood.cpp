#include "Gameplay/Effects/Blood.h"

#include "Core/Assets/AssetLifetime.h"
#include "Core/Profiling/ProfileZone.h"
#include "World/CollisionTrace.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace Abomination::Gameplay
{
    namespace
    {
        // Lighter than the pull the characters feel (which is stronger than the real one, for short jumps): the arcs of the
        // drops have to be seen.
        constexpr float Gravity = 9.8f;

        // A drop that has hit nothing by then is gone (seconds).
        constexpr float LongestFlight = 3.0f;

        // A drop is drawn as long as the way it flies in this time (seconds), at most this many times its width.
        constexpr float TailTime = 0.03f;
        constexpr float LongestTail = 6.0f;

        // Over the surface (meters). The scraps lie on top of the stains.
        constexpr float StainLift = 0.004f;
        constexpr float FleshLift = 0.012f;

        // A direction near axis: spread 0 is axis itself, 1 strays up to 45 degrees.
        glm::vec3 Stray(Core::Random& random, const glm::vec3& axis, float spread)
        {
            glm::vec3 offset;
            do
            {
                offset = {random.GetFloat(-1.0f, 1.0f), random.GetFloat(-1.0f, 1.0f), random.GetFloat(-1.0f, 1.0f)};
            } while (glm::dot(offset, offset) > 1.0f);
            const glm::vec3 direction = axis + offset * spread;
            const float length = glm::length(direction);
            return length > 1e-4f ? direction / length : axis;
        }

        // A stain of halfSize on the surface that stopped a drop flying with velocity: as long as the drop came in at a
        // slant. One that would hang over an edge is made smaller, or left out.
        void AddStain(Blood& blood, const World::ShotTargets& targets, const World::TraceResult& hit,
                      const glm::vec3& velocity, float halfSize, float shade)
        {
            const glm::vec3 normal(hit.hitNormal);
            const glm::vec3 point(hit.endPosition);

            // The way of the drop laid flat on the surface; straight into it, any direction on the surface.
            const glm::vec3 slide = velocity - normal * glm::dot(velocity, normal);
            const float speed = glm::length(slide);
            const glm::vec3 helper = std::abs(normal.y) > 0.9f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
            const glm::vec3 along = speed > 0.1f ? slide / speed : glm::normalize(glm::cross(helper, normal));
            const glm::vec3 across = glm::cross(normal, along);
            const float stretch = 1.0f + std::min(1.2f, speed * 0.25f);

            // The same surface under a point beside the hit: a short ray straight into it.
            const auto isOnSurface = [&](const glm::vec3& offset)
            {
                constexpr float Reach = 0.03f;
                const World::TraceResult trace = World::TraceShot(targets, glm::dvec3(point + offset + normal * Reach),
                                                                  glm::dvec3(point + offset - normal * Reach));
                return trace.fraction > 0.1 && trace.fraction < 0.9 && trace.surface == hit.surface;
            };
            for (const float scale : {1.0f, 0.6f, 0.35f})
            {
                const float size = halfSize * scale;
                const glm::vec3 right = along * size * stretch;
                const glm::vec3 up = across * size;
                constexpr float Edge = 0.8f;  // the corners of the texture are empty
                if (!isOnSurface(right * Edge) || !isOnSurface(-right * Edge) || !isOnSurface(up * Edge) ||
                    !isOnSurface(-up * Edge))
                    continue;

                // The larger, the more texels, so the texels of all stains are about as big.
                const std::size_t texture = size < 0.022f ? 0 : size < 0.045f ? 1 : 2;
                const float side = blood.random.GetFloat(0.0f, 1.0f) < 0.5f ? 1.0f : -1.0f;
                blood.stains.push_back({.position = point + normal * StainLift,
                                        .right = right,
                                        .up = up * side,
                                        .texture = blood.textures.stains[texture],
                                        .shade = shade});
                return;
            }
        }
    }

    BloodTextures LoadBloodTextures(Renderer::TextureStore& textures)
    {
        const auto load = [&textures](const char* name)
        { return textures.Load(std::string("Textures/Effects/") + name + ".png", Core::AssetLifetime::Global); };
        return {.drop = load("BloodDrop"),
                .flesh = load("Flesh"),
                .stains = {load("BloodStainSmall"), load("BloodStainMedium"), load("BloodStainLarge")}};
    }

    void SpawnBlood(Blood& blood, const Wound& wound)
    {
        const BloodSettings& settings = blood.settings;
        if (settings.dropCount <= 0)
            return;
        Core::Random& random = blood.random;
        const auto add = [&blood](const BloodDrop& drop)
        {
            if (blood.drops.size() < Blood::MaximumDropCount)
                blood.drops.push_back(drop);
        };

        const int count = std::max(1, static_cast<int>(std::lround(static_cast<float>(settings.dropCount) * wound.amount)));
        for (int index = 0; index < count; ++index)
        {
            // Back along the normal: slower, and spread wide. On along the shot: fast, some drops far ahead of the others.
            const bool isBack = random.GetFloat(0.0f, 1.0f) < wound.backPart;
            const glm::vec3 way = Stray(random, isBack ? wound.normal : wound.direction, isBack ? 0.7f : 0.45f);
            const float speed = settings.speed * (isBack ? random.GetFloat(0.15f, 0.45f) : random.GetFloat(0.25f, 1.0f));
            const glm::vec3 lift(0.0f, random.GetFloat(0.1f, 1.3f), 0.0f);
            add({.position = isBack ? wound.entry : wound.exit,
                 .velocity = way * speed + lift,
                 .halfSize = random.GetFloat(0.006f, 0.017f) * settings.size,
                 .shade = random.GetFloat(0.75f, 1.0f),
                 .leavesStain = random.GetFloat(0.0f, 1.0f) < settings.stainChance});
        }

        for (int index = 0; index < wound.fleshCount; ++index)
            add({.position = wound.exit,
                 .velocity = Stray(random, wound.direction, 0.7f) * settings.speed * random.GetFloat(0.3f, 0.8f) +
                             glm::vec3(0.0f, 1.5f, 0.0f),
                 .halfSize = random.GetFloat(0.02f, 0.035f) * settings.size,
                 .shade = random.GetFloat(0.8f, 1.0f),
                 .leavesStain = true,
                 .isFlesh = true,
                 .rotation = random.GetFloat(0.0f, glm::two_pi<float>()),
                 .rotationSpeed = random.GetFloat(-12.0f, 12.0f)});
    }

    void ThrowDrop(Blood& blood, const glm::vec3& position, const glm::vec3& velocity, float halfSize)
    {
        if (blood.settings.dropCount <= 0 || blood.drops.size() >= Blood::MaximumDropCount)
            return;
        blood.drops.push_back({.position = position,
                               .velocity = velocity,
                               .halfSize = halfSize * blood.settings.size,
                               .shade = blood.random.GetFloat(0.75f, 1.0f),
                               .leavesStain = true});
    }

    void UpdateBlood(Blood& blood, const World::ShotTargets& targets, float deltaTime)
    {
        PROFILE_ZONE();

        std::erase_if(blood.drops, [&](BloodDrop& drop)
        {
            drop.age += deltaTime;
            if (drop.age > LongestFlight)
                return true;
            drop.velocity.y -= Gravity * deltaTime;
            drop.rotation += drop.rotationSpeed * deltaTime;
            const glm::vec3 next = drop.position + drop.velocity * deltaTime;
            const World::TraceResult hit = World::TraceShot(targets, glm::dvec3(drop.position), glm::dvec3(next));
            if (hit.fraction >= 1.0)
            {
                drop.position = next;
                return false;
            }

            // It hit something. Water takes it in; a drop thrown out inside a wall has no surface to stain.
            const bool isStained = !hit.hasHitSky && !hit.startsInSolid && hit.surface != World::Surface::Water &&
                                   glm::dot(hit.hitNormal, hit.hitNormal) > 0.5;
            if (!isStained || !drop.leavesStain)
                return true;
            const float spread = drop.isFlesh ? blood.random.GetFloat(1.7f, 2.2f) : blood.random.GetFloat(1.8f, 3.6f);
            AddStain(blood, targets, hit, drop.velocity, drop.halfSize * spread, drop.shade);
            if (drop.isFlesh)
            {
                // The scrap stays lying where it fell.
                const glm::vec3 normal(hit.hitNormal);
                const glm::vec3 helper =
                    std::abs(normal.y) > 0.9f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
                const glm::vec3 tangent = glm::normalize(glm::cross(helper, normal));
                const glm::vec3 bitangent = glm::cross(normal, tangent);
                const float cosine = std::cos(drop.rotation) * drop.halfSize;
                const float sine = std::sin(drop.rotation) * drop.halfSize;
                blood.stains.push_back({.position = glm::vec3(hit.endPosition) + normal * FleshLift,
                                        .right = tangent * cosine + bitangent * sine,
                                        .up = bitangent * cosine - tangent * sine,
                                        .texture = blood.textures.flesh,
                                        .shade = drop.shade});
            }
            return true;
        });

        const auto maximum = static_cast<std::size_t>(std::max(blood.settings.maximumStainCount, 0));
        if (blood.stains.size() > maximum)
            blood.stains.erase(blood.stains.begin(),
                               blood.stains.begin() + static_cast<std::ptrdiff_t>(blood.stains.size() - maximum));
    }

    void AddStainSprites(const Blood& blood, Renderer::SpriteBatch& batch)
    {
        for (const BloodStain& stain : blood.stains)
            batch.AddQuad(stain.position, stain.right, stain.up, glm::vec4(glm::vec3(stain.shade), 1.0f), stain.texture,
                          Renderer::SpriteBlend::Alpha);
    }

    void AddBloodDropSprites(Blood& blood, const glm::vec3& eyes, Renderer::SpriteBatch& batch)
    {
        for (BloodDrop& drop : blood.drops)
        {
            const glm::vec3 toEyes = eyes - drop.position;
            const float distance = glm::length(toEyes);
            if (distance < 1e-3f)
                continue;

            // A strip from the drop back along its way, turned around that way to face the eyes. Seen from straight ahead
            // or behind it would have no width: there, like a scrap of flesh, it is a square facing the eyes.
            const float speed = glm::length(drop.velocity);
            const glm::vec3 way = speed > 1e-3f ? drop.velocity / speed : glm::vec3(0.0f, -1.0f, 0.0f);
            const glm::vec3 side = glm::cross(way, toEyes);
            const float sideLength = glm::length(side);
            Renderer::QuadPlace place;
            if (drop.isFlesh || sideLength < 0.15f * distance)
            {
                const glm::vec3 helper =
                    std::abs(toEyes.y) > 0.99f * distance ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
                const glm::vec3 right = glm::normalize(glm::cross(helper, toEyes));
                const glm::vec3 up = glm::cross(toEyes / distance, right);
                const float cosine = std::cos(drop.rotation) * drop.halfSize;
                const float sine = std::sin(drop.rotation) * drop.halfSize;
                place = {.center = drop.position, .right = right * cosine + up * sine, .up = up * cosine - right * sine};
            }
            else
            {
                const float halfLength = glm::clamp(speed * TailTime * 0.5f, drop.halfSize, drop.halfSize * LongestTail);
                place = {.center = drop.position - way * (halfLength - drop.halfSize),
                         .right = way * halfLength,
                         .up = side / sideLength * drop.halfSize};
            }
            batch.AddSolidQuad(place, drop.drawnPlace.value_or(place), glm::vec4(glm::vec3(drop.shade), 1.0f),
                               drop.isFlesh ? blood.textures.flesh : blood.textures.drop);
            drop.drawnPlace = place;
        }
    }

    void ClearBlood(Blood& blood)
    {
        blood.drops.clear();
        blood.stains.clear();
    }
}
