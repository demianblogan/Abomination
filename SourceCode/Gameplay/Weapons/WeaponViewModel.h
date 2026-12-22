#pragma once

#include "Gameplay/GameplayState.h"
#include "Gameplay/Weapons/PumpAction.h"
#include "Gameplay/Weapons/Axe.h"
#include "Gameplay/Weapons/WeaponHands.h"
#include "Gameplay/Weapons/WeaponSwitch.h"
#include "Gameplay/Weapons/WeaponViewModelMotion.h"
#include "Renderer/Assets/ModelStore.h"
#include "Renderer/Assets/ShaderStore.h"
#include "Renderer/Sprites/SpriteBatch.h"

#include <entt/entt.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <string_view>
#include <vector>

namespace Abomination::Gameplay
{
    // One weapon of the player as it is held (see WeaponViewModel::slots): its model, where it is and how it is turned
    // relative to the eyes (as WeaponViewModel::offset and rotation), the field of view it is drawn with, and whether the
    // hands are drawn on it.
    struct WeaponInHands
    {
        Renderer::ModelHandle model;
        glm::vec3 offset{0.0f};
        glm::vec3 rotation{0.0f};
        float verticalFOV = glm::radians(34.0f);
        bool hasHands = false;
    };

    // Component of the player: the weapon in their hands as they see it (a "view model"). It is not in the world: it is
    // drawn over the world, placed relative to the eyes (see Renderer::DrawWeaponViewModel), so it follows the view exactly
    // and never goes into walls. What the weapon does in the world (shots) is decided elsewhere.
    struct WeaponViewModel
    {
        Renderer::ModelHandle model;
        Renderer::ShaderHandle shaderProgram;

        // Where the middle of the model is relative to the eyes when held on the right: meters to the right, up (negative:
        // down) and forward (negative: in front, the eyes look along -Z). The model points forward along -Z.
        glm::vec3 offset{0.082f, -0.176f, -0.355f};

        // How the model is turned where it is held (radians): around the x axis of the eyes (up: the front of the model
        // rises), around y (to the left) and around its own length (z: the right side up), the last first.
        glm::vec3 rotation{0.0f};

        // Every weapon of the player (see WeaponSwitch), the source of the model, offset, rotation and verticalFOV here,
        // which are those of the one in the hands (slot), copied from it every frame (see ShowWeaponSlot): the Player
        // window and the settings file change the slots. slotDefaults keep how they were made, for the Reset button.
        std::array<WeaponInHands, WeaponSlotCount> slots{};
        std::array<WeaponInHands, WeaponSlotCount> slotDefaults{};
        WeaponSlot slot = WeaponSlot::Shotgun;

        // The sway, the bob and the breath of the weapon (see WeaponViewModelMotion), switched off in the Gameplay
        // options: the weapon then stays still in the hands but for the kick of a shot.
        bool isSwayEnabled = true;

        // Whether the hands are drawn on the weapon in the hands: only the shotgun has a pose of the hands.
        bool hasHands = true;

        // Where a swing of the axe has moved and turned it (see CalculateAxeSwingPose); nothing for the shotgun.
        AxeSwingPose swing;

        // How far below the weapon is while it is put away or taken out (meters, see CalculateWeaponSwitchDrop).
        float switchDrop = 0.0f;

        // How far below that it is, lowered out of sight (meters; the dying player lowers it, see PlayerDeath).
        float lowered = 0.0f;

        // The field of view the weapon is drawn with, apart from that of the world (radians, vertical). Narrower than the
        // world's 60 degrees: the weapon looks less stretched in depth, the way it is seen when held.
        float verticalFOV = glm::radians(34.0f);

        // How the weapon swings, lags and dips (see WeaponViewModelMotion.h).
        WeaponViewModelMotionSettings motionSettings;
        WeaponViewModelMotion motion;

        // Where the muzzle is in the model (meters): the flash appears there.
        glm::vec3 muzzle{0.0f};

        // Where the window that spent shells fly out of is in the model (meters), roughly: see FindShellWindow.
        glm::vec3 shellWindow{0.0f};

        // The pump that moves back and forth after every shot (see PumpAction.h).
        PumpAction pump;

        // The hands holding the weapon (see WeaponHands.h).
        WeaponHands hands;

        // How much longer the muzzle flash is shown (seconds; 0 or less: not shown), and what is new every shot: its rotation
        // and which of the flashes of the texture it is (see AddMuzzleFlash). isFlashNew: not drawn yet, so its first moment,
        // the brightest, is never missed, however long a frame takes.
        float flashTimeLeft = 0.0f;
        float flashRotation = 0.0f;
        int flashIndex = 0;
        bool isFlashNew = false;
    };

    // Where the muzzle of the weapon in the hands is relative to the eyes now (meters, eye space: see
    // CalculateWeaponViewModelMatrix).
    [[nodiscard]] glm::vec3 CalculateWeaponViewModelMuzzle(const WeaponViewModel& weaponViewModel);

    // The texture of the muzzle flash is a sheet (see Tools/TextureGenerator/MuzzleFlashTextures.cs): different flashes side
    // by side, and under each other the moments of its short life: the burst, the flames torn apart, the last wisps.
    inline constexpr int MuzzleFlashCount = 4;
    inline constexpr int MuzzleFlashMomentCount = 3;

    // Which moment of the flash is shown (0 the first) with timeLeft of its duration to go (seconds).
    [[nodiscard]] int CalculateMuzzleFlashMoment(float timeLeft, float duration);

    // Adds the flash of a shot to batch, if there is one now: at the muzzle of the weapon in the hands, facing the eyes.
    // eyesToWorld takes a point relative to the eyes into the world.
    void AddMuzzleFlash(const WeaponViewModel& weaponViewModel, const Effects& effects, const glm::mat4& eyesToWorld,
                        Renderer::SpriteBatch& batch);

    // The matrix that places the model relative to the eyes (see Renderer::DrawWeaponViewModel): the offset and the turn,
    // plus the motion. Every weapon is held on the right.
    [[nodiscard]] glm::mat4 CalculateWeaponViewModelMatrix(const WeaponViewModel& weaponViewModel);

    // The same with the axe at another pose of a swing than the one it is at now (see CalculateAxeTrail).
    [[nodiscard]] glm::mat4 CalculateWeaponViewModelMatrix(const WeaponViewModel& weaponViewModel, const AxeSwingPose& swing);

    // One cross line of the trail of the axe (see CalculateAxeTrail): the ends of the edge of the blade at a moment of the
    // strike (eye space, meters) and how opaque the trail is there.
    struct AxeTrailPoint
    {
        glm::vec3 inner{0.0f};
        glm::vec3 outer{0.0f};
        float opacity = 0.0f;
    };

    // The trail behind the blade of the axe now: where its edge was over the last AxeSettings::trailDuration seconds of
    // the strike, oldest first, fading as it gets older (opacity 0 at that age). The poses come from the times of the
    // swing, not from frames gone by, so the trail is smooth however few frames the quick strike takes. Empty when the
    // axe is not in the hands, the trail is off, or no strike is that recent.
    [[nodiscard]] std::vector<AxeTrailPoint> CalculateAxeTrail(const WeaponViewModel& weaponViewModel, const Axe& axe);

    // Shows the weapon of slot in the hands of weaponViewModel: its model, offset, rotation, field of view and hands.
    void ShowWeaponSlot(WeaponViewModel& weaponViewModel, WeaponSlot slot);

    // Puts the weapon of slot into the hands (see ShowWeaponSlot), ending what the one before was doing: the flash and
    // the cycle of the pump.
    void SwapWeaponViewModel(WeaponViewModel& weaponViewModel, WeaponSlot slot);

    // Once per frame (deltaTime, seconds): moves the weapon switch (see WeaponSwitch), moves the motion of the weapon of
    // the player with what the player does (see UpdateWeaponViewModelMotion) and works the pump after a shot, with its
    // sound.
    void UpdateWeaponViewModel(const GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio,
                               float deltaTime);
}
