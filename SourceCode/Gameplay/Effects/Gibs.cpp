#include "Gameplay/Effects/Gibs.h"

#include "Core/Scene/Name.h"
#include "Core/Scene/Transform.h"
#include "Gameplay/Effects/Effects.h"
#include "Gameplay/Enemies/LimpBody.h"
#include "Gameplay/Enemies/Monsters.h"
#include "Gameplay/GameplayState.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/ModelRenderer.h"
#include "World/CollisionTrace.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        // A part of a dog: its model, where its middle is in a standing dog (from the middle of the dog; the dog looks along
        // -Z; the game draws both DogScale times bigger), the piece of the limp body it is in, how fast it flies against the
        // others (heavy ones slower), how big the drops are that fall off it, and how many of it there are. The places and
        // names are those Tools/Blender/MakeDogGibs.py prints.
        struct DogPart
        {
            const char* name;
            glm::vec3 place;
            std::size_t piece;
            float speed;
            float dropSize;
            int count;
        };
        constexpr std::array DogParts{
            DogPart{"Head", {-0.061f, 0.248f, -0.338f}, DogLimpPiece::Head, 1.0f, 0.02f, 1},
            DogPart{"FrontLegLeft", {-0.118f, -0.106f, -0.159f}, DogLimpPiece::UpperArmLeft, 1.1f, 0.015f, 1},
            DogPart{"FrontLegRight", {0.024f, -0.106f, -0.2f}, DogLimpPiece::UpperArmRight, 1.1f, 0.015f, 1},
            DogPart{"HindLegLeft", {-0.023f, -0.089f, 0.324f}, DogLimpPiece::ThighLeft, 1.1f, 0.015f, 1},
            DogPart{"HindLegRight", {0.108f, -0.101f, 0.293f}, DogLimpPiece::ThighRight, 1.1f, 0.015f, 1},
            DogPart{"Rear", {0.023f, 0.133f, 0.273f}, DogLimpPiece::Rear, 0.75f, 0.02f, 1},
            DogPart{"Ribs", {0.0f, 0.08f, -0.05f}, DogLimpPiece::Chest, 0.75f, 0.0f, 1},
            DogPart{"Guts", {0.0f, 0.0f, 0.1f}, DogLimpPiece::Rear, 0.75f, 0.02f, 1},
            DogPart{"ScrapLarge", {0.0f, 0.08f, 0.0f}, DogLimpPiece::Chest, 1.1f, 0.012f, 2},
            DogPart{"ScrapBone", {0.0f, 0.12f, -0.15f}, DogLimpPiece::Chest, 1.2f, 0.012f, 1},
            DogPart{"ScrapSmall", {0.0f, 0.1f, 0.1f}, DogLimpPiece::Chest, 1.4f, 0.01f, 3},
        };

        // The legs in DogParts: one of the four, another in every burst, is torn to scraps.
        constexpr std::size_t FirstLeg = 1;
        constexpr std::size_t LegCount = 4;

        // How fast a part turns onto its flat side once it fell on a floor (radians per second).
        constexpr float LieDownSpeed = 9.0f;

        // A flying part loses a drop this often (seconds). It stains what it hits harder than this (meters per second).
        constexpr float DropInterval = 0.05f;
        constexpr float StainSpeed = 1.2f;

        // How fast a chunk of an old group sinks into the floor (half a second), and how deep before it is gone.
        constexpr float SinkSpeed = 0.3f;
        constexpr float SinkDepth = 0.15f;

        // How many sprays of blood a burst throws, in all directions, and how many heavy drops, which leave the big stains.
        constexpr int BloodSprayCount = 7;
        constexpr int HeavyDropCount = 16;

        // A direction of length 1 in a random direction (a random point in a cube, kept if it lies in the ball).
        glm::vec3 RandomDirection(Core::Random& random)
        {
            for (;;)
            {
                const glm::vec3 point(random.GetFloat(-1.0f, 1.0f), random.GetFloat(-1.0f, 1.0f),
                                      random.GetFloat(-1.0f, 1.0f));
                const float length = glm::length(point);
                if (length > 0.1f && length <= 1.0f)
                    return point / length;
            }
        }

        // A new chunk of the group, drawn as one of the gib models.
        Gib& CreateGib(Gibs& gibs, entt::registry& registry, std::uint64_t group, const GibModel& model)
        {
            const entt::entity entity = registry.create();
            registry.emplace<Core::Name>(entity, std::format("Gib of burst {}", group + 1));
            registry.emplace<Core::Transform>(entity, Core::Transform{.scale = glm::vec3(DogScale)});
            registry.emplace<Renderer::ModelRenderer>(entity, Renderer::ModelRenderer{
                .model = model.model,
                .shaderProgram = gibs.shaderProgram,
            });
            return gibs.gibs.emplace_back(Gib{.entity = entity,
                                              .thinAxis = model.thinAxis,
                                              .halfThickness = model.halfThickness,
                                              .group = group});
        }

        // Too many groups lying: the oldest ones that do not sink yet start to, every chunk of each together.
        void SinkOldestGroups(Gibs& gibs)
        {
            std::vector<std::uint64_t> lying;
            for (const Gib& gib : gibs.gibs)
                if (!gib.isSinking && std::ranges::find(lying, gib.group) == lying.end())
                    lying.push_back(gib.group);
            std::ranges::sort(lying);

            const auto excess = static_cast<std::ptrdiff_t>(lying.size()) - std::max(gibs.settings.maximumGroups, 0);
            for (std::ptrdiff_t index = 0; index < excess; ++index)
                for (Gib& gib : gibs.gibs)
                    if (gib.group == lying[static_cast<std::size_t>(index)])
                        gib.isSinking = true;
        }
    }

    bool DoesBodyBurst(const Health& health, bool isCorpse, const GibSettings& settings)
    {
        return health.isTornApart || (isCorpse && health.overkill >= settings.burstDamage);
    }

    glm::vec3 FindThinAxis(const glm::vec3& size)
    {
        if (size.x <= size.y && size.x <= size.z)
            return {1.0f, 0.0f, 0.0f};
        return size.y <= size.z ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(0.0f, 0.0f, 1.0f);
    }

    glm::quat TurnToLie(const glm::quat& rotation, const glm::vec3& thinAxis, const glm::vec3& normal, float maximumAngle)
    {
        // The end of the axis that points up already goes on up. The shortest turn from it to the normal is around the
        // direction across both (their cross product, as long as the sine of the angle between them).
        const glm::vec3 axis = rotation * thinAxis;
        const glm::vec3 up = glm::dot(axis, normal) < 0.0f ? -axis : axis;
        const glm::vec3 across = glm::cross(up, normal);
        const float sine = glm::length(across);
        if (sine < 1e-4f)
            return rotation;
        const float angle = std::min(std::atan2(sine, glm::dot(up, normal)), maximumAngle);
        return glm::normalize(glm::angleAxis(angle, across / sine) * rotation);
    }

    Gibs LoadGibs(Renderer::RenderAssets& renderAssets, Audio::AudioEngine& audio)
    {
        Gibs gibs;
        for (const DogPart& part : DogParts)
        {
            const Renderer::ModelHandle model = renderAssets.LoadModel(
                std::format("Models/Enemies/Gibs/Dog/{}.glb", part.name), Core::AssetLifetime::Global);
            const glm::vec3 size = renderAssets.models.Get(model).size;
            gibs.dogModels.push_back({.model = model,
                                      .thinAxis = FindThinAxis(size),
                                      .halfThickness = std::min({size.x, size.y, size.z}) * 0.5f * DogScale});
        }
        gibs.shaderProgram = renderAssets.shaders.Load("Shaders/Lit");

        // Two bodies bursting together are enough noise.
        gibs.burstSound = LoadGameSound(audio, "Sounds/Enemies/Gib", 1, Audio::SoundGroup::Effects, 2);
        return gibs;
    }

    glm::vec3 CalculateGibVelocity(const GibBurst& burst, const glm::vec3& place, float lightness,
                                   const GibSettings& settings, Core::Random& random)
    {
        // The blast: from a little before the wound, so what is right behind it is thrown on along the shot. A part next to it
        // gets up to twice as much as one half a meter away.
        const glm::vec3 away = place - (burst.wound - burst.shot * 0.15f);
        const float distance = glm::length(away);
        const glm::vec3 strayed = away / std::max(distance, 1e-3f) + RandomDirection(random) * 0.6f;
        const float nearness = 1.4f / (1.0f + distance);
        const glm::vec3 blast =
            strayed / std::max(glm::length(strayed), 1e-3f) * settings.speed * nearness * random.GetFloat(0.7f, 1.4f);

        const glm::vec3 along = burst.shot * settings.shotSpeed * random.GetFloat(0.4f, 1.4f);
        const glm::vec3 up(0.0f, settings.upSpeed * random.GetFloat(0.4f, 1.3f), 0.0f);
        return (blast + along + up) * burst.force * lightness;
    }

    void BurstIntoGibs(GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio, const GibBurst& burst)
    {
        Gibs& gibs = state.gibs;
        Blood& blood = state.effects.blood;
        const GibSettings& settings = gibs.settings;
        Core::Random& random = gibs.random;
        const glm::vec3 center = burst.body.position;
        const glm::vec3 shot = burst.shot;

        // The splash: fine drops all around and, most of them, on along the shot; heavy ones for the big stains.
        audio.Play(gibs.burstSound, center);
        for (int spray = 0; spray < BloodSprayCount; ++spray)
        {
            const glm::vec3 way = RandomDirection(random);
            SpawnBlood(blood, {.entry = center, .normal = way, .exit = center, .direction = way});
        }
        if (glm::dot(shot, shot) > 0.0f)
            SpawnBlood(blood, {.entry = burst.wound, .normal = -shot, .exit = burst.wound, .direction = shot, .amount = 4.0f,
                               .backPart = 0.2f, .fleshCount = 5});
        for (int drop = 0; drop < HeavyDropCount; ++drop)
        {
            const glm::vec3 velocity =
                RandomDirection(random) * random.GetFloat(1.0f, 3.5f) + shot * random.GetFloat(0.0f, 2.5f);
            ThrowDrop(blood, center, velocity, random.GetFloat(0.02f, 0.045f));
        }

        const std::uint64_t group = gibs.nextGroup++;
        const auto leg = static_cast<std::size_t>(random.GetFloat(0.0f, 1.0f) * static_cast<float>(LegCount));
        const std::size_t lostLeg = FirstLeg + std::min(leg, LegCount - 1);
        for (std::size_t index = 0; index < DogParts.size(); ++index)
        {
            const DogPart& part = DogParts[index];
            for (int copy = 0; copy < (index == lostLeg ? 0 : part.count); ++copy)
            {
                Gib& gib = CreateGib(gibs, registry, group, gibs.dogModels[index]);
                gib.dropSize = part.dropSize;

                // It starts where it was in the dog, as it stood there, or where that piece of the limp body lies (the scraps
                // in any place around theirs). No farther than the walls let it.
                const bool isLimp = part.piece < burst.pieces.size();
                const Core::Transform& piece = isLimp ? burst.pieces[part.piece] : burst.body;
                glm::vec3 start = isLimp ? piece.position : center + piece.rotation * part.place * DogScale;
                if (part.count > 1)
                    start += RandomDirection(random) * 0.12f * DogScale;
                Core::Transform& transform = registry.get<Core::Transform>(gib.entity);
                transform.position = glm::vec3(World::TraceBox(state.shotTargets.walls, glm::dvec3(center), glm::dvec3(start),
                                                               glm::dvec3(static_cast<double>(gib.halfThickness)))
                                                   .endPosition);
                transform.rotation = piece.rotation;

                // It tumbles over forwards along its flight, more or less.
                const glm::vec3 velocity = CalculateGibVelocity(burst, start, part.speed, settings, random);
                gib.motion.velocity = velocity;
                const glm::vec3 axis = glm::cross(Core::WorldUp, velocity / std::max(glm::length(velocity), 1e-3f)) +
                                       RandomDirection(random) * 0.7f;
                gib.motion.spinAxis = glm::length(axis) > 1e-3f ? glm::normalize(axis) : Core::WorldUp;
                gib.motion.spinSpeed = settings.spinSpeed * part.speed * random.GetFloat(0.5f, 1.0f);
            }
        }

        SinkOldestGroups(gibs);
    }

    void UpdateGibs(GameplayState& state, entt::registry& registry, World::BrushSet brushes,
                    float deltaTime)
    {
        Gibs& gibs = state.gibs;
        const GibSettings& settings = gibs.settings;
        for (Gib& gib : gibs.gibs)
        {
            Core::Transform& transform = registry.get<Core::Transform>(gib.entity);

            // Its group is too old: it sinks into the floor (the chunks still in the air too), and is gone once under it.
            if (gib.isSinking)
            {
                const float step = SinkSpeed * deltaTime;
                gib.sunkDepth += step;
                transform.position.y -= step;
                continue;
            }

            if (gib.isResting)
            {
                // It may still have to turn the rest of the way onto its flat side.
                if (gib.floorNormal.has_value())
                    transform.rotation = TurnToLie(transform.rotation, gib.thinAxis, *gib.floorNormal,
                                                   LieDownSpeed * deltaTime);
                continue;
            }

            // Drops fall off it as it flies.
            Blood& blood = state.effects.blood;
            gib.secondsToDrop -= deltaTime;
            if (gib.dropSize > 0.0f && gib.secondsToDrop <= 0.0f)
            {
                gib.secondsToDrop = DropInterval * gibs.random.GetFloat(0.6f, 1.4f);
                ThrowDrop(blood, transform.position, gib.motion.velocity * 0.4f,
                          gib.dropSize * gibs.random.GetFloat(0.5f, 1.2f));
            }

            // It falls, tumbles and bounces (see Tumble); meat hardly bounces.
            const BounceSettings bounce{.bounce = settings.bounce, .slide = settings.slide, .spinKept = 0.4f,
                                        .restSpeed = settings.restSpeed};
            const glm::vec3 velocity = gib.motion.velocity;
            const TumbleStep step = Tumble(gib.motion, transform, brushes, state.physicsSettings.gravity,
                                           static_cast<double>(gib.halfThickness), bounce, deltaTime);
            gib.isResting = step.hasStopped;

            // On a floor it stops tumbling and turns onto its flat side.
            if (step.hasHit && step.normal.y >= FloorNormalY)
            {
                gib.floorNormal = step.normal;
                gib.motion.spinSpeed = 0.0f;
            }
            if (gib.floorNormal.has_value())
                transform.rotation = TurnToLie(transform.rotation, gib.thinAxis, *gib.floorNormal, LieDownSpeed * deltaTime);

            // It stains what it hits, and bleeds out under itself where it stays.
            if (gib.dropSize > 0.0f && step.hasHit && (step.speedIntoSurface > StainSpeed || step.hasStopped))
            {
                const glm::vec3 along = velocity - step.normal * glm::dot(velocity, step.normal);
                ThrowDrop(blood, transform.position, along - step.normal * 3.0f,
                          gib.dropSize * (step.hasStopped ? 2.5f : 1.8f));
            }
        }

        // The chunks under the floor are gone.
        std::erase_if(gibs.gibs, [&registry](const Gib& gib)
        {
            if (gib.sunkDepth < SinkDepth)
                return false;
            registry.destroy(gib.entity);
            return true;
        });
    }

    void ClearGibs(Gibs& gibs, entt::registry& registry)
    {
        for (const Gib& gib : gibs.gibs)
            registry.destroy(gib.entity);
        gibs.gibs.clear();
    }
}
