#pragma once

#include "Gameplay/GameplayState.h"
#include "Gameplay/Weapons/PumpAction.h"
#include "Gameplay/Weapons/WeaponHands.h"
#include "Gameplay/Weapons/WeaponSwitch.h"
#include "Gameplay/Weapons/WeaponViewModelMotion.h"
#include "Renderer/Assets/ModelStore.h"
#include "Renderer/Assets/ShaderStore.h"

#include <entt/entt.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <string_view>

namespace Abomination::Gameplay
{
    // Which side of the screen the weapon is held on. Modern shooters hold it on the right; Quake held it in the middle.
    enum class WeaponViewModelSide
    {
        Left,
        Center,
        Right,
    };

    // Names for the debug overlay, in the order of the enum values: from left to right, like the radio buttons.
    inline constexpr std::array<std::string_view, 3> WeaponViewModelSideNames = {"Left", "Center", "Right"};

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

        // The model, the offset and the rotation of every weapon (see WeaponSwitch): model, offset and rotation above are
        // those of the one in the hands, taken from here when it changes (and the offset and the rotation given back, so
        // what the Player window changes stays with the weapon). Whether the hands are drawn on it: the axe has no pose of
        // the hands yet.
        std::array<Renderer::ModelHandle, WeaponSlotCount> slotModels{};
        std::array<glm::vec3, WeaponSlotCount> slotOffsets{};
        std::array<glm::vec3, WeaponSlotCount> slotRotations{};
        std::array<bool, WeaponSlotCount> slotHasHands{};
        bool hasHands = true;

        // How far below the weapon is while it is put away or taken out (meters, see CalculateWeaponSwitchDrop).
        float switchDrop = 0.0f;

        // How far below that it is, lowered out of sight (meters; the dying player lowers it, see PlayerDeath).
        float lowered = 0.0f;

        WeaponViewModelSide side = WeaponViewModelSide::Right;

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

        // How much longer the muzzle flash is shown (seconds; 0 or less: not shown) and its rotation, new every shot.
        float flashTimeLeft = 0.0f;
        float flashRotation = 0.0f;
    };

    // Where the muzzle of the weapon in the hands is relative to the eyes now (meters, eye space: see
    // CalculateWeaponViewModelMatrix).
    [[nodiscard]] glm::vec3 CalculateWeaponViewModelMuzzle(const WeaponViewModel& weaponViewModel);

    // The matrix that places the model relative to the eyes (see Renderer::DrawWeaponViewModel): the offset, with its
    // sideways part taken to the left for WeaponViewModelSide::Left and removed for WeaponViewModelSide::Center, plus the
    // motion.
    // The model itself is not mirrored on the left: a mirrored weapon would have its parts on the wrong side.
    [[nodiscard]] glm::mat4 CalculateWeaponViewModelMatrix(const WeaponViewModel& weaponViewModel);

    // Puts the weapon of slot into the hands of weaponViewModel: its model, offset, rotation and hands (the offset and the
    // rotation of the one in the hands, from, kept for it).
    void SwapWeaponViewModel(WeaponViewModel& weaponViewModel, WeaponSlot from, WeaponSlot to);

    // Once per frame (deltaTime, seconds): moves the weapon switch (see WeaponSwitch), moves the motion of the weapon of
    // the player with what the player does (see UpdateWeaponViewModelMotion) and works the pump after a shot, with its
    // sound.
    void UpdateWeaponViewModel(const GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio,
                               float deltaTime);
}
