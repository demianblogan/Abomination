#pragma once

#include "Core/Math/Random.h"
#include "Gameplay/Effects/Particles.h"
#include "Renderer/Assets/TextureStore.h"
#include "Renderer/Sprites/SpriteBatch.h"
#include "World/Surface.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <vector>

// The visual effects of shots: the flash and smoke at the muzzle, sparks and dust where a pellet hits a wall, blood where
// it hits a character, and the marks pellets leave on walls. Only for the eyes: nothing in the game depends on them.
namespace Abomination::Gameplay
{
    // The textures of the effects (made by Tools/TextureGenerator), loaded once for the whole game.
    struct EffectTextures
    {
        Renderer::TextureHandle muzzleFlash;
        Renderer::TextureHandle spark;
        Renderer::TextureHandle smoke;
        Renderer::TextureHandle dust;
        Renderer::TextureHandle pelletMark;
        Renderer::TextureHandle blood;

        // What flies off a surface the axe hits, and its cut in wood (see SpawnAxeImpact).
        Renderer::TextureHandle woodChip;
        Renderer::TextureHandle earthClod;
        Renderer::TextureHandle waterDrop;
        Renderer::TextureHandle axeCut;
        Renderer::TextureHandle ripple;
        Renderer::TextureHandle spray;

        // The marks on a body: the cut of the axe and the hole of a pellet, bloody.
        Renderer::TextureHandle bloodyCut;
        Renderer::TextureHandle bloodyHole;

        // The flipbooks of the flames (see Fires.h).
        Renderer::TextureHandle fire;
        Renderer::TextureHandle candleFire;
    };

    [[nodiscard]] EffectTextures LoadEffectTextures(Renderer::TextureStore& textures);

    // Values a designer tunes (in the Effects tab of the World window of the debug overlay). Sizes are half sizes in
    // meters, speeds in meters per second, times in seconds.
    struct EffectSettings
    {
        // Sparks at a wall of stone or iron: bright, fast, short, falling.
        int sparkCount = 10;
        float sparkSpeed = 4.0f;
        float sparkLifetime = 1.0f;
        float sparkHalfSize = 0.025f;

        // Dust at a wall: slow puffs that grow and fade.
        int dustCount = 2;
        float dustSpeed = 0.7f;
        float dustLifetime = 0.7f;
        float dustHalfSize = 0.12f;

        // Blood at a character: drops that fly off and fall.
        int bloodCount = 6;
        float bloodSpeed = 2.5f;
        float bloodLifetime = 0.5f;
        float bloodHalfSize = 0.035f;

        // The flash at the muzzle, drawn with the weapon in the hands (half size in the space of the eyes, see
        // AddMuzzleFlash), and the smoke that drifts from the muzzle into the world.
        // flashGlow: how much brighter than its texture the flash is (an sRGB color: 1.2 is about half as much light again).
        float flashDuration = 0.05f;
        float flashHalfSize = 0.13f;
        float flashGlow = 1.2f;
        int smokeCount = 3;
        float smokeLifetime = 0.9f;
        float smokeHalfSize = 0.12f;

        // The light of the flash (see MuzzleLight.h): the light at 1 m, how far it reaches (meters), its color (sRGB, as
        // picked) and how long it takes to fade out (seconds; a little longer than the flash sprite, light lingers).
        float flashLightIntensity = 40.0f;
        float flashLightRange = 9.0f;
        glm::vec3 flashLightColor{1.0f, 0.75f, 0.45f};
        float flashLightDuration = 0.08f;

        // The marks of pellets on walls: their half size, and how many stay before the oldest disappear.
        float markHalfSize = 0.065f;

        // A blow of the axe: how many bits fly off the surface (sparks off stone and iron, chips off wood, clods off
        // earth, drops off water), how fast, for how long, their half size; and the half length of the cut in wood.
        int axeBitCount = 8;
        float axeBitSpeed = 2.5f;
        float axeBitLifetime = 0.8f;
        float axeBitHalfSize = 0.03f;
        float axeCutHalfSize = 0.16f;

        // A blow into water: the spray thrown up (puffs of foam and drops), and rings spreading on the surface - how wide
        // they get (half size, meters) and how long they last.
        float splashSprayHalfSize = 0.18f;
        float splashSpeed = 3.5f;
        float rippleHalfSize = 0.7f;
        float rippleLifetime = 1.2f;

        // A pellet: how many chips or clods it knocks off wood or earth, and how big its splash in water is (1: as big
        // as a blow of the axe).
        int pelletBitCount = 3;
        float pelletSplashStrength = 0.35f;

        // And the thin jet it throws up out of the water: how many drops, and how fast the highest of them flies (meters per
        // second: at 7.5 it rises about a meter), puffs of spray along with them.
        int pelletJetDropCount = 14;
        float pelletJetSpeed = 7.5f;
        int maximumMarkCount = 64;
    };

    // A mark on a wall (a decal): a small flat quad lying on the surface where a pellet hit.
    struct Decal
    {
        glm::vec3 position{0.0f};
        glm::vec3 normal{0.0f, 1.0f, 0.0f};
        float rotation = 0.0f;

        // What is drawn and how big (half size, meters): none means the mark of a pellet (EffectTextures::pelletMark,
        // EffectSettings::markHalfSize).
        Renderer::TextureHandle texture{};
        float halfSize = 0.0f;
    };

    // A ring spreading on the water from where something hit it: it grows from nothing and fades.
    struct Ripple
    {
        glm::vec3 position{0.0f};
        glm::vec3 normal{0.0f, 1.0f, 0.0f};

        // When it started (Effects::time), and how much later than the hit (the second and third ring follow the first).
        float startTime = 0.0f;

        // How big it gets, of EffectSettings::rippleHalfSize.
        float scale = 1.0f;
    };

    // Everything the effects need between frames.
    struct Effects
    {
        EffectTextures textures;
        EffectSettings settings;
        ParticleSystem particles;

        // The marks, oldest first; beyond maximumMarkCount the oldest one is removed.
        std::vector<Decal> decals;

        // The rings on the water, oldest first; gone once they have faded.
        std::vector<Ripple> ripples;

        Core::Random random;

        // Seconds since the game started, for the flames and their flicker.
        float time = 0.0f;
    };

    // A pellet hit a surface made of surface at point, facing normal (a unit vector): dust and a mark, with sparks off
    // stone and iron, chips off wood, clods off earth (on a body, a bloody hole for the mark); off water only a small
    // splash and a ring.
    void SpawnWallImpact(Effects& effects, const glm::vec3& point, const glm::vec3& normal,
                         World::Surface surface = World::Surface::Stone);

    // The blade of the axe hit a surface made of surface at point (facing normal, a unit vector): sparks off stone and
    // iron, chips off wood (and a cut lying along cutDirection, cutScale times its size, if not 0, see FitCut), clods off
    // earth, a splash and rings off water, a bloody cut in a body, nothing off cloth. No smoke or dust: it is
    // not a shot.
    void SpawnAxeImpact(Effects& effects, const glm::vec3& point, const glm::vec3& normal, World::Surface surface,
                        const glm::vec3& cutDirection, float cutScale);

    // A pellet flying along direction (a unit vector) hit a character at point: drops of blood.
    void SpawnBloodImpact(Effects& effects, const glm::vec3& point, const glm::vec3& direction);

    // A shot: smoke drifting from the muzzle (in the world) forward along forward.
    void SpawnMuzzleSmoke(Effects& effects, const glm::vec3& muzzle, const glm::vec3& forward);

    // Adds the marks on walls and the rings on the water as flat quads.
    void AddDecalSprites(const Effects& effects, Renderer::SpriteBatch& batch);

    // Removes every particle and mark (when the level is replaced).
    void ClearEffects(Effects& effects);
}
