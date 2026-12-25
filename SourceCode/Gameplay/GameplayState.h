#pragma once

#include "Audio/SoundEvent.h"
#include "Gameplay/Camera/FreeFlyCameraController.h"
#include "Gameplay/Camera/AimAssist.h"
#include "Gameplay/Camera/StickLook.h"
#include "Gameplay/Characters/DamageKind.h"
#include "Gameplay/Effects/Crows.h"
#include "Gameplay/Effects/Effects.h"
#include "Gameplay/Effects/Flies.h"
#include "Gameplay/Effects/FogWisps.h"
#include "Gameplay/Effects/Gibs.h"
#include "Gameplay/Effects/WindLitter.h"
#include "Gameplay/Effects/WorldSounds.h"
#include "Gameplay/Enemies/Corpses.h"
#include "Gameplay/Enemies/DogMind.h"
#include "Gameplay/Letters/Letters.h"
#include "Gameplay/Player/Footsteps.h"
#include "Gameplay/Player/PlayerController.h"
#include "Gameplay/Player/Flashlight.h"
#include "Gameplay/Player/PlayerDeath.h"
#include "Gameplay/Player/Vibration.h"
#include "Gameplay/Weapons/MuzzleLight.h"
#include "Gameplay/Weapons/Shells.h"
#include "Physics/CharacterMovement.h"
#include "World/BrushGrid.h"
#include "World/ShotTargets.h"
#include "World/CollisionBrush.h"

#include <entt/entt.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace Abomination::Audio
{
    class AudioEngine;
}

namespace Abomination::Renderer
{
    struct RenderAssets;
}

namespace Abomination::World
{
    struct PlayerStart;
}

namespace Abomination::Gameplay
{
    // Who the input controls and whose eyes the scene is drawn through: the player, or the free-fly camera (F2).
    enum class ControlMode
    {
        Player,
        FreeFlyCamera,
    };

    // The sounds of the player and what is needed to notice when to play them (see UpdatePlayerSounds).
    struct PlayerSounds
    {
        // The voice of the player jumping (an effort sound) and the feet landing on the ground.
        Audio::SoundEventHandle jump;
        Audio::SoundEventHandle land;

        // The voice of the player when hurt, when killed and when healed (a sigh of relief), the sound of a blow by its
        // kind, and the beat of the heart at low health (see DamageReaction).
        Audio::SoundEventHandle hurt;
        Audio::SoundEventHandle death;
        Audio::SoundEventHandle relief;
        std::array<Audio::SoundEventHandle, DamageKindCount> hits;
        Audio::SoundEventHandle heartbeat;

        // The chord of GAME OVER after the death (see PlayerDeath).
        Audio::SoundEventHandle gameOver;

        // The player stood on the ground in the last tick, and their vertical speed then (meters per second, negative
        // while falling). A landing is noticed one tick later, when the physics has already stopped the fall, so the
        // speed of the fall is taken from here.
        bool wasOnGround = true;
        float previousVerticalSpeed = 0.0f;
    };

    // The sounds of the dogs, played where the dog is (see UpdateMonsters): a bark when it notices the player, the bite
    // that hurts, the landing of a leap, a yelp when hit, and its death.
    struct DogSounds
    {
        Audio::SoundEventHandle bark;
        Audio::SoundEventHandle leap;
        Audio::SoundEventHandle land;
        Audio::SoundEventHandle hurt;
        Audio::SoundEventHandle death;

        // The paws, by the surface under them.
        SurfaceSteps steps;
    };

    // The sounds of picking things up, one for each kind of thing whatever it gives. Health has none of its own: the player
    // sighs with relief (PlayerSounds::relief).
    struct PickupSounds
    {
        Audio::SoundEventHandle armor;
        Audio::SoundEventHandle shells;
        Audio::SoundEventHandle shotgun;
        Audio::SoundEventHandle letter;
        Audio::SoundEventHandle flashlight;
    };

    // What the gameplay systems share between frames: the entities the input controls, the controllers that turn input
    // into what those entities do, and the settings of their movement. The components of the entities live in the
    // registry; this holds only the entity numbers. Application owns it and passes it to the systems (PlayerSystem.h,
    // FreeFlyCameraSystem.h, ViewSystem.h), which are free functions like every other system.
    struct GameplayState
    {
        ControlMode controlMode = ControlMode::Player;

        // The player, and the free-fly camera: a debug "noclip" view that flies through walls.
        entt::entity player = entt::null;
        entt::entity freeFlyCamera = entt::null;

        PlayerController playerController;
        FreeFlyCameraController freeFlyCameraController;

        // The gamepad: its right stick turning the view, the help near an enemy, and what makes it vibrate.
        StickLook stickLook;
        AimAssist aimAssist;
        Vibration vibration;

        // Gravity and other settings of the physical world, and how the player walks (speed, acceleration, friction,
        // steps). Changed in the Movement tab of the Player window of the debug overlay (the gravity in the World window).
        Physics::PhysicsSettings physicsSettings;
        Physics::MovementSettings movementSettings;

        // The death of the player: the fall of the view, the fade to black, GAME OVER (see PlayerDeath.h).
        PlayerDeath playerDeath;

        PlayerSounds playerSounds;
        // Their steps (see Footsteps.h).
        Footsteps footsteps;
        DogSounds dogSounds;

        // The monsters of the level (see Monsters.h); replaced when the level is.
        std::vector<entt::entity> monsters;

        // What lies in the level to be picked up (see Pickups.h); the taken ones stay in the list but are gone from the
        // registry.
        std::vector<entt::entity> pickups;

        // How many things the player has picked up so far, and the kinds of the last ones (numbers in GetPickupKinds): number
        // n is at n % size. The HUD remembers how many it has seen and flashes the numbers the new ones add to.
        int pickupCount = 0;
        std::array<std::size_t, 4> lastPickups{};
        PickupSounds pickupSounds;

        // The letters of the story (see Letters.h).
        Letters letters;

        // Whether a glowing line is drawn around them (an option of the player, see Renderer::ModelOutline).
        bool arePickupOutlinesEnabled = true;

        // How every dog sees, hears, moves and bites (tuned in the Enemy window, see DogMind.h).
        DogSettings dogSettings;

        // At most this many bodies of dead monsters stay in the level (tuned in the Enemies window); the next death to
        // number a body by (see Corpse::order).
        int maximumCorpses = 16;
        CorpseSettings corpseSettings;

        // What the player switched off in the Gameplay options: the jerks of the view at shots and blows (ViewRecoil,
        // the punch of DamageReaction) and its dip at landing (LandingDip). They still move; the view does not follow.
        bool isScreenShakeEnabled = true;
        bool isLandingDipEnabled = true;
        std::uint64_t nextCorpseOrder = 0;

        // Debug (the Enemies window): the monsters stand and decide nothing; the senses of the dogs are drawn; the navmesh
        // is drawn.
        bool areMonstersFrozen = false;
        bool areDogSensesVisible = false;
        bool isNavMeshVisible = false;

        // Debug (the Enemies window): dogs asked to be placed in front of the player, as targets (with Freeze, they stand
        // still), placed by the application at the next tick.
        int dogsToPlace = 0;

        // Debug (the Enemies window, --dogs): how many dogs of a pack asked to be placed around the front of the player (see
        // PlaceDogPack).
        int packToPlace = 0;

        // Debug (the Player window): one of every pickup asked to be laid out in front of the player, at the next tick.
        bool arePickupsDue = false;

        // What shots and blows of the axe hit in the level (see World::Level::GetShotTargets): the walls, the water and the
        // models. Set by the application every tick.
        World::ShotTargets shotTargets;

        // Debug (the Player window, and the benchmark): blows still hit the player with every reaction, but take no
        // health or armor, so the player never dies.
        bool isPlayerInvulnerable = false;

        // Memory the boxes of the other characters are made in every tick, while a character moves (see
        // GatherCharacterBoxes): kept here so it is reused instead of allocated again. Holds nothing that matters between
        // ticks.
        std::vector<World::CollisionBrush> characterBoxMemory;

        // The visual effects of shots (see Effects.h).
        Effects effects;

        // The wisps of fog the wind carries over the ground (see FogWisps.h).
        FogWisps fogWisps;

        // The dead leaves and twigs it lifts and lays down (see WindLitter.h).
        WindLitter windLitter;

        // The crows circling far away over the roofs (see Crows.h).
        Crows crows;

        // The flies over the bodies (see Flies.h).
        Flies flies;

        // The fires, the lake, the crows and the flies heard (see WorldSounds.h).
        WorldSounds worldSounds;

        // The light of the shots (see MuzzleLight.h).
        MuzzleLight muzzleLight;

        // The flashlight of the player (see Flashlight.h).
        Flashlight flashlight;

        // The spent shells thrown out by the pump (see Shells.h).
        Shells shells;

        // The chunks of bodies torn apart by shots (see Gibs.h).
        Gibs gibs;
    };

    // Tells the model store how the gameplay needs its models split (the bolt of the shotgun is taken out of its body, see
    // ModelPartSplit). Called before anything loads them: the level may show the shotgun before the player gets it.
    void PrepareGameplayModels(Renderer::RenderAssets& renderAssets);

    // Creates the player at the player start of the level and the free-fly camera waiting at their eyes, looking the
    // same way, loads the sounds of the player and gives them the shotgun in their hands (see WeaponViewModel). The player is
    // controlled first.
    [[nodiscard]] GameplayState CreateGameplayState(entt::registry& registry, const World::PlayerStart& playerStart,
                                                    Audio::AudioEngine& audio, Renderer::RenderAssets& renderAssets);

    // Loads a sound event of the game for the whole game (see AudioEngine::LoadSoundEvent) and sets how many copies of it
    // may play at once. The volumes are tuned in the Audio window of the debug overlay.
    [[nodiscard]] Audio::SoundEventHandle LoadGameSound(Audio::AudioEngine& audio, const std::string& path,
                                                        int variantCount, Audio::SoundGroup group, int maxVoices);
}
