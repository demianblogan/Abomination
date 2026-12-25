#include "Gameplay/GameplayState.h"

#include "Audio/AudioEngine.h"
#include "Gameplay/Characters/Armor.h"
#include "Gameplay/Characters/Health.h"
#include "Gameplay/Player/DamageReaction.h"
#include "Gameplay/Player/LandingDip.h"
#include "Gameplay/Player/Player.h"
#include "Gameplay/Weapons/Ammo.h"
#include "Gameplay/Weapons/Axe.h"
#include "Gameplay/Weapons/ViewRecoil.h"
#include "Gameplay/Weapons/Weapon.h"
#include "Gameplay/Weapons/WeaponSwitch.h"
#include "Gameplay/Weapons/WeaponViewModel.h"
#include "Gameplay/Weapons/WeaponWheel.h"
#include "Renderer/Assets/RenderAssets.h"
#include "World/PlayerStart.h"

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace Abomination::Gameplay
{
    namespace
    {
        constexpr std::string_view ShotgunPath = "Models/Weapons/Shotgun.glb";
        constexpr std::string_view AxePath = "Models/Weapons/Axe.glb";

        // How high the middle of the barrel of the shotgun is in its model (meters).
        constexpr float ShotgunBarrelHeight = 0.0957f;

        // Where the axe is held relative to the eyes (see WeaponViewModel::offset) and how it is turned there: the model
        // lies along -Z with the edge up (see Tools/Blender/PrepareAxe.py); turned over on its length (the edge down),
        // then its front raised (63 degrees), the head stands up at the right with the edge forward, turned 12 degrees to
        // the left to show the side of the blade. Tuned in the Player window (In hands tab), Copy gives these lines.
        constexpr glm::vec3 AxeOffset{0.200f, -0.230f, -0.588f};
        constexpr glm::vec3 AxeRotation{glm::radians(63.4f), glm::radians(11.9f), glm::radians(180.0f)};
        constexpr float AxeVerticalFOV = glm::radians(33.0f);
        constexpr std::string_view ShotgunBoltPartName = "Bolt";

        // The window of the shotgun that spent shells fly out of: on the right side of its body (the receiver), above the
        // loading gate. The model has no part for the window itself, so it is found from these two.
        glm::vec3 FindShellWindow(const Renderer::Model& model)
        {
            const auto findPart = [&model](std::string_view name) -> const Renderer::ModelPart*
            {
                const auto part = std::ranges::find(model.parts, name, &Renderer::ModelPart::name);
                return part != model.parts.end() ? &*part : nullptr;
            };

            const Renderer::ModelPart* body = findPart("Body_low_Shotgun_0");
            const Renderer::ModelPart* loader = findPart("Loader_low_Shotgun_0");
            if (body == nullptr || loader == nullptr)
                return glm::vec3(0.0f);

            return {body->center.x + body->size.x * 0.5f, body->center.y, loader->center.z};
        }

        // The sounds of the player.
        PlayerSounds LoadPlayerSounds(Audio::AudioEngine& audio)
        {
            // The feet: one landing at a time, a new one cuts the old one off. The voice of the player (a jump is a short
            // effort sound, the feet only push off): one cry at a time. The blows and the heart are heard in the body.
            PlayerSounds sounds;
            sounds.land = LoadGameSound(audio, "Sounds/Player/Land", 3, Audio::SoundGroup::Effects, 1);
            sounds.jump = LoadGameSound(audio, "Sounds/Player/Voice/Jump", 3, Audio::SoundGroup::Voice, 1);
            sounds.hurt = LoadGameSound(audio, "Sounds/Player/Voice/Hurt", 3, Audio::SoundGroup::Voice, 1);
            sounds.death = LoadGameSound(audio, "Sounds/Player/Voice/Death", 3, Audio::SoundGroup::Voice, 1);
            sounds.relief = LoadGameSound(audio, "Sounds/Player/Voice/Relief", 3, Audio::SoundGroup::Voice, 1);
            const Audio::SoundEventHandle meleeHit =
                LoadGameSound(audio, "Sounds/Player/HitMelee", 1, Audio::SoundGroup::Effects, 2);
            sounds.hits[static_cast<std::size_t>(DamageKind::Melee)] = meleeHit;
            // The teeth of a dog, in the flesh of the player: this is the whole sound of its bite.
            sounds.hits[static_cast<std::size_t>(DamageKind::Bite)] =
                LoadGameSound(audio, "Sounds/Enemies/Dog/Bite", 1, Audio::SoundGroup::Effects, 2);
            sounds.heartbeat = LoadGameSound(audio, "Sounds/Player/Heartbeat", 1, Audio::SoundGroup::Effects, 2);

            // The blow of a melee hit is quieter: at full volume it drowned the cry of the player.
            audio.GetSoundEvent(meleeHit)->volume = 0.5f;

            // A heart always beats at the same pitch: a changing one does not sound like a heart.
            audio.GetSoundEvent(sounds.heartbeat)->pitchVariation = 0.0f;

            // GAME OVER: a piece of music, always at its own pitch.
            sounds.gameOver = LoadGameSound(audio, "Sounds/UI/GameOver", 1, Audio::SoundGroup::Music, 1);
            audio.GetSoundEvent(sounds.gameOver)->pitchVariation = 0.0f;
            return sounds;
        }

        // The sounds of the axe: the swing (one at a time, a new one cuts the last off; quiet, so it does not draw the
        // ear), and the blows by surface, five recordings each. Earth and cloth both give a dull thud, a body (living or in
        // a sack) a punch; the water, for want of a splash, a softer thud. The dull thuds of wood, earth and water are
        // mostly low tones, which the ear hears as quieter than the ring of stone or metal at the same peak: they are
        // played louder than recorded (a volume above 1 amplifies them; their peaks are at -1 dB, so 1.8 still leaves
        // them room in the mix of the other sounds).
        AxeSounds LoadAxeSounds(Audio::AudioEngine& audio)
        {
            AxeSounds sounds;
            sounds.swing = LoadGameSound(audio, "Sounds/Weapons/Axe/Swing", 3, Audio::SoundGroup::Effects, 1);
            audio.GetSoundEvent(sounds.swing)->volume = 0.3f;
            const auto hit = [&](World::Surface surface, const std::string& name, int variantCount)
            {
                sounds.hits[static_cast<std::size_t>(surface)] =
                    LoadGameSound(audio, "Sounds/Weapons/Axe/Hit" + name, variantCount, Audio::SoundGroup::Effects, 2);
            };
            hit(World::Surface::Stone, "Stone", 5);
            hit(World::Surface::Metal, "Metal", 5);
            hit(World::Surface::Wood, "Wood", 5);
            hit(World::Surface::Earth, "Earth", 5);
            hit(World::Surface::Cloth, "Earth", 5);
            hit(World::Surface::Water, "Water", 3);
            hit(World::Surface::Body, "Body", 5);
            for (const World::Surface surface : {World::Surface::Wood, World::Surface::Earth, World::Surface::Cloth})
                audio.GetSoundEvent(sounds.hits[static_cast<std::size_t>(surface)])->volume = 1.8f;
            audio.GetSoundEvent(sounds.hits[static_cast<std::size_t>(World::Surface::Water)])->volume = 1.4f;
            return sounds;
        }

        // The sound of the weapon wheel: in the interface, so the slow motion and the muffle of the world leave it as it
        // is. It keeps its pitch exactly: the pitch of every segment is a note (see CalculateWheelHoverPitch). Quiet: it only
        // confirms the pointer, under the sounds of the game.
        WeaponWheelSounds LoadWeaponWheelSounds(Audio::AudioEngine& audio)
        {
            WeaponWheelSounds sounds;
            sounds.hover = LoadGameSound(audio, "Sounds/UI/WheelHover", 1, Audio::SoundGroup::Interface, 2);
            audio.GetSoundEvent(sounds.hover)->pitchVariation = 0.0f;
            audio.GetSoundEvent(sounds.hover)->volume = 0.4f;
            return sounds;
        }

        // The sounds of picking things up. The recordings are not equally loud (paper rustles, plates bang): the volumes
        // bring them together.
        PickupSounds LoadPickupSounds(Audio::AudioEngine& audio)
        {
            const auto load = [&audio](const std::string& name, float volume)
            {
                const Audio::SoundEventHandle event =
                    LoadGameSound(audio, "Sounds/Pickups/" + name, 1, Audio::SoundGroup::Effects, 2);
                audio.GetSoundEvent(event)->volume = volume;
                return event;
            };
            return {.armor = load("Armor", 0.55f),
                    .shells = load("Shells", 1.4f),
                    .shotgun = load("Shotgun", 1.2f),
                    .letter = load("Letter", 1.8f),
                    .flashlight = load("Flashlight", 1.5f)};
        }

        // The sounds of the dogs: every one at most twice at once (two dogs barking together are enough of a pack).
        DogSounds LoadDogSounds(Audio::AudioEngine& audio)
        {
            DogSounds sounds;
            sounds.bark = LoadGameSound(audio, "Sounds/Enemies/Dog/Bark", 1, Audio::SoundGroup::Monsters, 2);
            sounds.leap = LoadGameSound(audio, "Sounds/Enemies/Dog/Leap", 1, Audio::SoundGroup::Monsters, 2);
            sounds.land = LoadGameSound(audio, "Sounds/Enemies/Dog/Land", 1, Audio::SoundGroup::Monsters, 2);
            sounds.hurt = LoadGameSound(audio, "Sounds/Enemies/Dog/Hurt", 1, Audio::SoundGroup::Monsters, 2);
            sounds.death = LoadGameSound(audio, "Sounds/Enemies/Dog/Death", 1, Audio::SoundGroup::Monsters, 2);
            sounds.steps = LoadSurfaceSteps(audio, Audio::SoundGroup::Monsters, 6, 0.7f);
            return sounds;
        }

        // The weapons of the player: the axe in the hands at the start, the shotgun in slot 2 (see WeaponSwitch), and what
        // the shotgun shoots and how it sounds.
        void GiveWeapons(entt::registry& registry, entt::entity player, Audio::AudioEngine& audio,
                         Renderer::RenderAssets& renderAssets)
        {
            const Renderer::ModelHandle shotgun =
                renderAssets.LoadModel(std::string(ShotgunPath), Core::AssetLifetime::Global);
            const Renderer::Model& shotgunModel = renderAssets.models.Get(shotgun);
            const Renderer::ModelHandle axe = renderAssets.LoadModel(std::string(AxePath), Core::AssetLifetime::Global);
            WeaponViewModel& weaponViewModel = registry.emplace<WeaponViewModel>(player, WeaponViewModel{
                .model = shotgun,
                .shaderProgram = renderAssets.shaders.Load("Shaders/Lit"),

                // The model points along -Z, so its front is the end of the barrel. Not its middle: the shotgun has two tubes
                // there, the barrel above and the magazine under it, and the fire comes out of the upper one.
                .muzzle = {shotgunModel.front.x, ShotgunBarrelHeight, shotgunModel.front.z},
                .shellWindow = FindShellWindow(shotgunModel),

                // The pump, the slide behind it and the bolt in the window (taken out of the body, see
                // PrepareGameplayModels) move together when the pump is worked; the weapon is turned to the chest around a
                // point along its length.
                .pump = {
                    .partNames = {"Pump_low_Shotgun_0", "Slide_low_Shotgun_0", std::string(ShotgunBoltPartName)},
                    .modelLength = shotgunModel.size.z,
                },

                // The hands hold it, as they were posed on it in Blender (see WeaponHands).
                .hands = {
                    .model = renderAssets.LoadModel("Models/Weapons/Hands.glb", Core::AssetLifetime::Global),
                },
            });

            // The slots, the axe in the hands.
            weaponViewModel.slots[static_cast<std::size_t>(WeaponSlot::Axe)] = {
                .model = axe, .offset = AxeOffset, .rotation = AxeRotation, .verticalFOV = AxeVerticalFOV};
            weaponViewModel.slots[static_cast<std::size_t>(WeaponSlot::Shotgun)] = {
                .model = shotgun,
                .offset = weaponViewModel.offset,
                .rotation = weaponViewModel.rotation,
                .verticalFOV = weaponViewModel.verticalFOV,
                .hasHands = true,
            };
            weaponViewModel.slotDefaults = weaponViewModel.slots;
            registry.emplace<WeaponSwitch>(player);
            registry.emplace<WeaponWheel>(player).sounds = LoadWeaponWheelSounds(audio);
            registry.emplace<Axe>(player).sounds = LoadAxeSounds(audio);
            SwapWeaponViewModel(weaponViewModel, WeaponSlot::Axe);

            // One recording of the shot, its pitch changed by up to 5% every shot; a little quieter than recorded, so it does
            // not drown the blows and steps around it.
            Weapon& weapon = registry.emplace<Weapon>(player);
            weapon.fireSound = LoadGameSound(audio, "Sounds/Weapons/Shotgun/Fire", 1, Audio::SoundGroup::Effects, 2);
            audio.GetSoundEvent(weapon.fireSound)->volume = 0.7f;

            // The click of the trigger when the shells run out.
            weapon.emptySound = LoadGameSound(audio, "Sounds/Weapons/Shotgun/DryFire", 1, Audio::SoundGroup::Effects, 1);

            // The pump after a shot: one recording of both clacks, back and forward (see PumpSoundBackClackTime).
            weapon.pumpSound = LoadGameSound(audio, "Sounds/Weapons/Shotgun/Pump", 1, Audio::SoundGroup::Effects, 1);

            // The confirmation that a shot hurt or killed something (temporary sounds from Kenney's Impact Sounds).
            weapon.hitSound = LoadGameSound(audio, "Sounds/Weapons/Hit", 3, Audio::SoundGroup::Effects, 2);
            weapon.killSound = LoadGameSound(audio, "Sounds/Weapons/Kill", 3, Audio::SoundGroup::Effects, 2);
        }
    }

    void PrepareGameplayModels(Renderer::RenderAssets& renderAssets)
    {
        // The bolt of the shotgun is a piece of its body: the curved light surface in the window on the right side
        // (+X), 7.7 cm long, inside a frame. The box and the texture rectangle were read from the model file (in the
        // coordinates of the body; the frame uses another part of the texture, so the rectangle leaves it in the body).
        // Behind the bolt stays a dark copy of it: the opening it uncovers when it slides back with the pump.
        renderAssets.models.SetPartSplits(std::string(ShotgunPath), {Renderer::ModelPartSplit{
            .sourcePartName = "Body_low_Shotgun_0",
            .partName = std::string(ShotgunBoltPartName),
            .boxMinimum = {0.0005f, 0.0098f, -0.0792f},
            .boxMaximum = {0.0089f, 0.0276f, -0.0017f},
            .texCoordMinimum = {0.285f, 0.19f},
            .texCoordMaximum = {0.33f, 0.31f},
            .backingPartName = "BoltOpening",
            .backingTexturePath = "Textures/Weapons/ShotgunOpening.png",
        }});
    }

    GameplayState CreateGameplayState(entt::registry& registry, const World::PlayerStart& playerStart,
                                      Audio::AudioEngine& audio, Renderer::RenderAssets& renderAssets)
    {
        GameplayState state;
        state.player = SpawnPlayer(registry, playerStart);

        const glm::vec3 eyePosition = playerStart.boxCenter + glm::vec3(0.0f, PlayerEyeHeight, 0.0f);
        state.freeFlyCamera = SpawnFreeFlyCamera(registry, eyePosition, playerStart.yaw);

        state.playerSounds = LoadPlayerSounds(audio);
        state.footsteps = LoadFootsteps(audio);
        state.worldSounds = LoadWorldSounds(audio);
        state.pickupSounds = LoadPickupSounds(audio);
        state.flashlight.clickSound =
            LoadGameSound(audio, "Sounds/Player/FlashlightClick", 1, Audio::SoundGroup::Effects, 2);
        state.dogSounds = LoadDogSounds(audio);
        state.effects.textures = LoadEffectTextures(renderAssets.textures);
        state.effects.blood.textures = LoadBloodTextures(renderAssets.textures);
        state.windLitter.texture =
            renderAssets.textures.Load("Textures/Effects/Leaves.png", Core::AssetLifetime::Global);
        state.crows.texture = renderAssets.textures.Load("Textures/Effects/Crow.png", Core::AssetLifetime::Global);
        state.flies.texture = renderAssets.textures.Load("Textures/Effects/Fly.png", Core::AssetLifetime::Global);
        // Numbers, not colors, and read smoothly: fog has no crisp texels.
        state.fogWisps.texture =
            renderAssets.textures.Load("Textures/Effects/FogNoise.png", Core::AssetLifetime::Global,
                                       Renderer::TextureEncoding::Raw, Renderer::TextureFiltering::Smooth);
        state.shells = LoadShells(renderAssets, audio);
        state.gibs = LoadGibs(renderAssets, audio);

        registry.emplace<LandingDip>(state.player);
        registry.emplace<DamageReaction>(state.player);
        registry.emplace<ViewRecoil>(state.player);

        // The player starts with full health, no armor, the axe alone and no ammunition (pickups give the rest).
        registry.emplace<Health>(state.player);
        registry.emplace<Armor>(state.player);
        registry.emplace<Ammo>(state.player);
        GiveWeapons(registry, state.player, audio, renderAssets);

        return state;
    }

    Audio::SoundEventHandle LoadGameSound(Audio::AudioEngine& audio, const std::string& path, int variantCount,
                                          Audio::SoundGroup group, int maxVoices)
    {
        const Audio::SoundEventHandle event = audio.LoadSoundEvent(path, variantCount, group, Core::AssetLifetime::Global);
        audio.GetSoundEvent(event)->maxVoices = maxVoices;
        return event;
    }
}
