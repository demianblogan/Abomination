#include "Gameplay/Effects/Effects.h"

#include "Core/Assets/AssetLifetime.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>

namespace Abomination::Gameplay
{
    namespace
    {
        // A mark lies this far in front of its wall (meters), so it is drawn over the wall and not inside it.
        constexpr float MarkLift = 0.004f;

        // A random direction within the half of all directions around axis (a unit vector), leaning towards it by
        // focus: 0 spreads over the whole half, 1 goes straight along axis.
        glm::vec3 RandomDirectionAround(Core::Random& random, const glm::vec3& axis, float focus)
        {
            // A random direction of all: three random numbers from -1 to 1, tried until they fall inside the ball of
            // radius 1 (so every direction is equally likely), then made unit length.
            glm::vec3 direction;
            do
            {
                direction = glm::vec3(random.GetFloat(-1.0f, 1.0f), random.GetFloat(-1.0f, 1.0f), random.GetFloat(-1.0f, 1.0f));
            } while (glm::dot(direction, direction) > 1.0f || glm::dot(direction, direction) < 0.0001f);
            direction = glm::normalize(direction);

            // Flipped into the half of axis, then pulled towards it.
            if (glm::dot(direction, axis) < 0.0f)
                direction = -direction;
            return glm::normalize(glm::mix(direction, axis, focus));
        }

        // Two directions lying on a surface facing normal, perpendicular to it and to each other: the axes a decal of
        // rotation 0 is drawn along. Any direction not parallel to the normal gives the first one; +Y, unless the
        // surface is a floor or a ceiling, then +X.
        std::pair<glm::vec3, glm::vec3> CalculateDecalAxes(const glm::vec3& normal)
        {
            const bool isFloorOrCeiling = std::abs(normal.y) >= 0.9f;
            const glm::vec3 helper = isFloorOrCeiling ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
            const glm::vec3 tangent = glm::normalize(glm::cross(helper, normal));
            return {tangent, glm::cross(normal, tangent)};
        }

        // Something hit the water at point (its surface facing normal): a burst of foam and a column of drops thrown up,
        // falling back, and rings spreading one after another. strength 1 is a blow of the axe: three rings, 24 drops;
        // less is smaller (a pellet), with one ring.
        void SpawnSplash(Effects& effects, const glm::vec3& point, const glm::vec3& normal, float strength)
        {
            const EffectSettings& settings = effects.settings;
            Core::Random& random = effects.random;
            constexpr float FullTurn = 2.0f * std::numbers::pi_v<float>;

            // Puffs of foam: rising a little, growing, fading fast.
            const auto scaled = [strength](int count)
            { return std::max(1, static_cast<int>(static_cast<float>(count) * strength)); };
            for (int puff = 0; puff < scaled(4); ++puff)
                effects.particles.Emit(Particle{
                    .position = point + normal * 0.05f,
                    .velocity = RandomDirectionAround(random, normal, 0.8f) * settings.splashSpeed * strength *
                                random.GetFloat(0.2f, 0.5f),
                    .lifetime = random.GetFloat(0.35f, 0.55f),
                    .startHalfSize = settings.splashSprayHalfSize * 0.6f * std::sqrt(strength),
                    .endHalfSize = settings.splashSprayHalfSize * 1.4f * std::sqrt(strength),
                    .rotation = random.GetFloat(0.0f, FullTurn),
                    .startColor = {1.0f, 1.0f, 1.0f, 0.9f},
                    .endColor = {1.0f, 1.0f, 1.0f, 0.0f},
                    .gravityScale = 0.6f,
                    .drag = 2.0f,
                    .texture = effects.textures.spray,
                });

            // The drops: a column thrown up, the larger ones higher, falling back into the water.
            for (int drop = 0; drop < scaled(24); ++drop)
            {
                const float size = random.GetFloat(0.5f, 1.4f);
                effects.particles.Emit(Particle{
                    .position = point + normal * 0.03f,
                    .velocity = RandomDirectionAround(random, normal, 0.75f) * settings.splashSpeed * std::sqrt(strength) *
                                random.GetFloat(0.5f, 1.2f),
                    .lifetime = random.GetFloat(0.6f, 1.0f),
                    .startHalfSize = settings.axeBitHalfSize * size,
                    .endHalfSize = settings.axeBitHalfSize * size * 0.7f,
                    .rotation = random.GetFloat(0.0f, FullTurn),
                    .startColor = {1.0f, 1.0f, 1.0f, 1.0f},
                    .endColor = {1.0f, 1.0f, 1.0f, 0.3f},
                    .gravityScale = 1.0f,
                    .drag = 0.3f,
                    .texture = effects.textures.waterDrop,
                });
            }

            // The rings, a fifth of a second apart; the faded ones are dropped first.
            std::erase_if(effects.ripples, [&](const Ripple& ripple)
                          { return effects.time - ripple.startTime > settings.rippleLifetime; });
            const int ringCount = strength >= 1.0f ? 3 : 1;
            for (int ring = 0; ring < ringCount; ++ring)
                effects.ripples.push_back(Ripple{
                    .position = point + normal * MarkLift,
                    .normal = normal,
                    .startTime = effects.time + 0.2f * static_cast<float>(ring),
                    .scale = std::sqrt(strength),
                });
        }

        // A pellet went into the water at point: it is fast and small, so the water closes behind it and shoots up in a
        // narrow jet, the drops of one jet strung out from the surface to its top.
        void SpawnWaterJet(Effects& effects, const glm::vec3& point, const glm::vec3& normal)
        {
            const EffectSettings& settings = effects.settings;
            Core::Random& random = effects.random;
            constexpr float FullTurn = 2.0f * std::numbers::pi_v<float>;

            // Every jet of a shot is of another height.
            const float jetSpeed = settings.pelletJetSpeed * random.GetFloat(0.65f, 1.0f);
            for (int drop = 0; drop < settings.pelletJetDropCount; ++drop)
            {
                // The drops of the top fly the straightest.
                const float rise = random.GetFloat(0.35f, 1.0f);
                const float size = random.GetFloat(0.5f, 1.1f);
                effects.particles.Emit(Particle{
                    .position = point + normal * 0.03f,
                    .velocity = RandomDirectionAround(random, normal, 0.7f + 0.25f * rise) * jetSpeed * rise,
                    .lifetime = 0.35f + 0.55f * rise,
                    .startHalfSize = settings.axeBitHalfSize * size,
                    .endHalfSize = settings.axeBitHalfSize * size * 0.6f,
                    .rotation = random.GetFloat(0.0f, FullTurn),
                    .startColor = {1.0f, 1.0f, 1.0f, 1.0f},
                    .endColor = {1.0f, 1.0f, 1.0f, 0.2f},
                    .gravityScale = 1.0f,
                    .drag = 0.3f,
                    .texture = effects.textures.waterDrop,
                });
            }

            // The spray round the jet: puffs that rise with it, each a little higher, and are blown apart.
            for (int puff = 0; puff < 3; ++puff)
                effects.particles.Emit(Particle{
                    .position = point + normal * 0.08f,
                    .velocity = normal * jetSpeed * (0.25f + 0.2f * static_cast<float>(puff)) * random.GetFloat(0.8f, 1.2f),
                    .lifetime = random.GetFloat(0.3f, 0.5f),
                    .startHalfSize = settings.splashSprayHalfSize * 0.35f,
                    .endHalfSize = settings.splashSprayHalfSize * 1.1f,
                    .rotation = random.GetFloat(0.0f, FullTurn),
                    .startColor = {1.0f, 1.0f, 1.0f, 0.75f},
                    .endColor = {1.0f, 1.0f, 1.0f, 0.0f},
                    .gravityScale = 0.7f,
                    .drag = 1.5f,
                    .texture = effects.textures.spray,
                });
        }

        // Bits thrown off a solid surface: sparks off stone and iron, chips off wood, clods off earth (count of them, see
        // EffectSettings::axeBit...). Nothing off cloth, water or a dead body (its heart has stopped: no blood spurts).
        void EmitSurfaceBits(Effects& effects, const glm::vec3& point, const glm::vec3& normal, World::Surface surface,
                             int count)
        {
            const EffectSettings& settings = effects.settings;
            Core::Random& random = effects.random;

            // What flies off: its sprite, how it is blended, how it changes color as it dies, and how it flies (focus:
            // how close to the normal; gravity; drag).
            Particle bit{
                .startHalfSize = settings.axeBitHalfSize,
                .endHalfSize = settings.axeBitHalfSize,
                .startColor = {1.0f, 1.0f, 1.0f, 1.0f},
                .endColor = {1.0f, 1.0f, 1.0f, 0.0f},
                .gravityScale = 1.0f,
                .drag = 0.5f,
            };
            float focus = 0.4f;
            switch (surface)
            {
            case World::Surface::Stone:
            case World::Surface::Metal:
                bit.texture = effects.textures.spark;
                bit.blend = Renderer::SpriteBlend::Additive;
                bit.endColor = {1.0f, 0.6f, 0.2f, 0.0f};
                bit.endHalfSize = settings.axeBitHalfSize * 0.5f;
                bit.drag = 1.0f;
                focus = 0.3f;
                break;
            case World::Surface::Wood:
                bit.texture = effects.textures.woodChip;
                break;
            case World::Surface::Earth:
                bit.texture = effects.textures.earthClod;
                break;
            case World::Surface::Water:
            case World::Surface::Cloth:
            case World::Surface::Body:
                return;
            }

            for (int index = 0; index < count; ++index)
            {
                Particle particle = bit;
                particle.position = point + normal * 0.02f;
                particle.velocity =
                    RandomDirectionAround(random, normal, focus) * settings.axeBitSpeed * random.GetFloat(0.5f, 1.2f);
                particle.lifetime = settings.axeBitLifetime * random.GetFloat(0.7f, 1.3f);
                particle.rotation = random.GetFloat(0.0f, 2.0f * std::numbers::pi_v<float>);
                particle.rotationSpeed = surface == World::Surface::Wood ? random.GetFloat(-12.0f, 12.0f) : 0.0f;
                effects.particles.Emit(particle);
            }
        }

        void AddDecal(Effects& effects, const Decal& decal)
        {
            // The oldest disappears when there are too many.
            effects.decals.push_back(decal);
            const auto maximum = static_cast<std::size_t>(std::max(effects.settings.maximumMarkCount, 0));
            while (effects.decals.size() > maximum)
                effects.decals.erase(effects.decals.begin());
        }
    }

    EffectTextures LoadEffectTextures(Renderer::TextureStore& textures)
    {
        const auto load = [&textures](const char* name)
        {
            return textures.Load(std::string("Textures/Effects/") + name + ".png", Core::AssetLifetime::Global);
        };

        return EffectTextures{
            .muzzleFlash = load("MuzzleFlash"),
            .spark = load("Spark"),
            .smoke = load("Smoke"),
            .dust = load("Dust"),
            .pelletMark = load("PelletMark"),
            .blood = load("Blood"),
            .woodChip = load("WoodChip"),
            .earthClod = load("EarthClod"),
            .waterDrop = load("WaterDrop"),
            .axeCut = load("AxeCut"),
            .ripple = load("Ripple"),
            .spray = load("Spray"),
            .bloodyCut = load("BloodyCut"),
            .bloodyHole = load("BloodyHole"),
            .fire = load("Fire"),
            .candleFire = load("CandleFire"),
        };
    }

    void SpawnWallImpact(Effects& effects, const glm::vec3& point, const glm::vec3& normal, World::Surface surface)
    {
        const EffectSettings& settings = effects.settings;
        Core::Random& random = effects.random;

        // Water: a small splash, a jet thrown up and a ring, no mark.
        if (surface == World::Surface::Water)
        {
            SpawnSplash(effects, point, normal, settings.pelletSplashStrength);
            SpawnWaterJet(effects, point, normal);
            return;
        }

        // Sparks only off stone and iron; chips off wood, clods off earth. A dead body does not bleed out: only the mark.
        const bool sparks = surface == World::Surface::Stone || surface == World::Surface::Metal;
        if (!sparks)
            EmitSurfaceBits(effects, point, normal, surface, settings.pelletBitCount);

        for (int spark = 0; sparks && spark < settings.sparkCount; ++spark)
        {
            effects.particles.Emit(Particle{
                .position = point + normal * 0.02f,
                .velocity = RandomDirectionAround(random, normal, 0.3f) * settings.sparkSpeed * random.GetFloat(0.6f, 1.2f),
                .lifetime = settings.sparkLifetime * random.GetFloat(0.7f, 1.3f),
                .startHalfSize = settings.sparkHalfSize,
                .endHalfSize = settings.sparkHalfSize * 0.5f,
                .startColor = {1.0f, 1.0f, 1.0f, 1.0f},
                .endColor = {1.0f, 0.6f, 0.2f, 0.0f},
                .gravityScale = 1.0f,
                .drag = 1.0f,
                .texture = effects.textures.spark,
                .blend = Renderer::SpriteBlend::Additive,
            });
        }

        for (int puff = 0; puff < settings.dustCount; ++puff)
        {
            effects.particles.Emit(Particle{
                .position = point + normal * 0.05f,
                .velocity = RandomDirectionAround(random, normal, 0.6f) * settings.dustSpeed * random.GetFloat(0.5f, 1.2f),
                .lifetime = settings.dustLifetime * random.GetFloat(0.8f, 1.2f),
                .startHalfSize = settings.dustHalfSize * 0.4f,
                .endHalfSize = settings.dustHalfSize,
                .rotation = random.GetFloat(0.0f, 2.0f * std::numbers::pi_v<float>),
                .rotationSpeed = random.GetFloat(-1.0f, 1.0f),
                .startColor = {1.0f, 1.0f, 1.0f, 0.8f},
                .endColor = {1.0f, 1.0f, 1.0f, 0.0f},
                .gravityScale = 0.05f,
                .drag = 3.0f,
                .texture = effects.textures.dust,
            });
        }

        // The mark: a bloody hole in a body, a bullet hole anywhere else.
        const bool isBody = surface == World::Surface::Body;
        AddDecal(effects, Decal{
            .position = point + normal * MarkLift,
            .normal = normal,
            .rotation = random.GetFloat(0.0f, 2.0f * std::numbers::pi_v<float>),
            .texture = isBody ? effects.textures.bloodyHole : Renderer::TextureHandle{},
            .halfSize = isBody ? settings.markHalfSize * 1.3f : 0.0f,
        });
    }

    void SpawnAxeImpact(Effects& effects, const glm::vec3& point, const glm::vec3& normal, World::Surface surface,
                        const glm::vec3& cutDirection, float cutScale)
    {
        const EffectSettings& settings = effects.settings;
        if (surface == World::Surface::Water)
        {
            SpawnSplash(effects, point, normal, 1.0f);
            return;
        }
        if (surface == World::Surface::Cloth)
            return;
        EmitSurfaceBits(effects, point, normal, surface, settings.axeBitCount);

        // The cut, in wood or a body (bloody): along the way the blade went over the surface (the texture lies along its
        // first axis).
        const bool isBody = surface == World::Surface::Body;
        if ((surface != World::Surface::Wood && !isBody) || cutScale <= 0.0f)
            return;
        const auto [tangent, bitangent] = CalculateDecalAxes(normal);
        AddDecal(effects, Decal{
            .position = point + normal * MarkLift,
            .normal = normal,
            .rotation = std::atan2(glm::dot(cutDirection, bitangent), glm::dot(cutDirection, tangent)),
            .texture = isBody ? effects.textures.bloodyCut : effects.textures.axeCut,
            .halfSize = settings.axeCutHalfSize * cutScale,
        });
    }

    void SpawnBloodImpact(Effects& effects, const glm::vec3& point, const glm::vec3& direction)
    {
        const EffectSettings& settings = effects.settings;
        Core::Random& random = effects.random;

        // The drops fly on mostly the way the pellet went (out of the other side), some back towards the shooter.
        for (int drop = 0; drop < settings.bloodCount; ++drop)
        {
            const glm::vec3 axis = random.GetFloat(0.0f, 1.0f) < 0.7f ? direction : -direction;
            effects.particles.Emit(Particle{
                .position = point,
                .velocity = RandomDirectionAround(random, axis, 0.4f) * settings.bloodSpeed * random.GetFloat(0.5f, 1.2f),
                .lifetime = settings.bloodLifetime * random.GetFloat(0.7f, 1.3f),
                .startHalfSize = settings.bloodHalfSize,
                .endHalfSize = settings.bloodHalfSize * 0.7f,
                .rotation = random.GetFloat(0.0f, 2.0f * std::numbers::pi_v<float>),
                .startColor = {1.0f, 1.0f, 1.0f, 1.0f},
                .endColor = {1.0f, 1.0f, 1.0f, 0.0f},
                .gravityScale = 1.0f,
                .drag = 0.5f,
                .texture = effects.textures.blood,
            });
        }
    }

    void SpawnMuzzleSmoke(Effects& effects, const glm::vec3& muzzle, const glm::vec3& forward)
    {
        const EffectSettings& settings = effects.settings;
        Core::Random& random = effects.random;

        for (int puff = 0; puff < settings.smokeCount; ++puff)
        {
            effects.particles.Emit(Particle{
                .position = muzzle,
                .velocity = RandomDirectionAround(random, forward, 0.7f) * random.GetFloat(0.5f, 1.5f),
                .lifetime = settings.smokeLifetime * random.GetFloat(0.7f, 1.3f),
                .startHalfSize = settings.smokeHalfSize * 0.3f,
                .endHalfSize = settings.smokeHalfSize,
                .rotation = random.GetFloat(0.0f, 2.0f * std::numbers::pi_v<float>),
                .rotationSpeed = random.GetFloat(-0.8f, 0.8f),
                .startColor = {1.0f, 1.0f, 1.0f, 0.5f},
                .endColor = {1.0f, 1.0f, 1.0f, 0.0f},
                .gravityScale = -0.03f,
                .drag = 2.5f,
                .texture = effects.textures.smoke,
            });
        }
    }

    void AddDecalSprites(const Effects& effects, Renderer::SpriteBatch& batch)
    {
        for (const Decal& decal : effects.decals)
        {
            // The two directions lying on the wall, turned by the rotation of the mark.
            const auto [tangent, bitangent] = CalculateDecalAxes(decal.normal);
            const float cosine = std::cos(decal.rotation);
            const float sine = std::sin(decal.rotation);
            const bool isPelletMark = decal.halfSize <= 0.0f;
            const float halfSize = isPelletMark ? effects.settings.markHalfSize : decal.halfSize;

            batch.AddQuad(decal.position, (tangent * cosine + bitangent * sine) * halfSize,
                          (bitangent * cosine - tangent * sine) * halfSize, glm::vec4(1.0f),
                          isPelletMark ? effects.textures.pelletMark : decal.texture, Renderer::SpriteBlend::Alpha);
        }

        // The rings on the water: growing fast at first and slower later (1 - (1 - t)^2), fading as they grow.
        for (const Ripple& ripple : effects.ripples)
        {
            const float t = (effects.time - ripple.startTime) / std::max(effects.settings.rippleLifetime, 1e-3f);
            if (t <= 0.0f || t >= 1.0f)
                continue;
            const float halfSize = effects.settings.rippleHalfSize * ripple.scale * (1.0f - (1.0f - t) * (1.0f - t));
            const auto [tangent, bitangent] = CalculateDecalAxes(ripple.normal);
            batch.AddQuad(ripple.position, tangent * halfSize, bitangent * halfSize, glm::vec4(1.0f, 1.0f, 1.0f, 1.0f - t),
                          effects.textures.ripple, Renderer::SpriteBlend::Alpha);
        }
    }

    void ClearEffects(Effects& effects)
    {
        effects.particles.Clear();
        effects.decals.clear();
        effects.ripples.clear();
    }
}
