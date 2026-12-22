#include "Gameplay/Weapons/WeaponViewModel.h"

#include "Audio/AudioEngine.h"
#include "Gameplay/Weapons/Weapon.h"
#include "Physics/CharacterBody.h"

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Abomination::Gameplay
{
    glm::mat4 CalculateWeaponViewModelMatrix(const WeaponViewModel& weaponViewModel)
    {
        return CalculateWeaponViewModelMatrix(weaponViewModel, weaponViewModel.swing);
    }

    glm::mat4 CalculateWeaponViewModelMatrix(const WeaponViewModel& weaponViewModel, const AxeSwingPose& swing)
    {
        glm::vec3 position = weaponViewModel.offset + swing.offset;
        const glm::vec3& rotation = weaponViewModel.rotation;
        const WeaponViewModelMotion& motion = weaponViewModel.motion;
        position += weaponViewModel.isSwayEnabled
                        ? CalculateWeaponViewModelMotionOffset(motion, weaponViewModel.motionSettings)
                        : glm::vec3(0.0f, 0.0f, motion.recoilBack);
        position.y -= weaponViewModel.lowered + weaponViewModel.switchDrop;

        // The matrices apply from the right (the last one first): the model is tilted on its side around its barrel (+Z:
        // a positive angle turns the right side up, counter-clockwise as the player sees it); turned around a point along
        // it (see PumpActionSettings::turnPivot), to the left (+Y) and up (+X: -Z, forward, towards +Y, up), so the barrel
        // swings across; turned up around its middle by the recoil; turned by a swing of the axe around its middle, in the
        // axes of the eyes; and placed relative to the eyes.
        const PumpAction& pump = weaponViewModel.pump;
        constexpr glm::vec3 Right(1.0f, 0.0f, 0.0f);
        constexpr glm::vec3 Up(0.0f, 1.0f, 0.0f);
        constexpr glm::vec3 Back(0.0f, 0.0f, 1.0f);
        glm::mat4 matrix = glm::translate(glm::mat4(1.0f), position);
        matrix = glm::rotate(matrix, swing.rotation.z, Back);
        matrix = glm::rotate(matrix, swing.rotation.y, Up);
        matrix = glm::rotate(matrix, swing.rotation.x, Right);
        matrix = glm::rotate(matrix, weaponViewModel.motion.recoilPitch, Right);
        matrix = glm::rotate(matrix, rotation.x, Right);
        matrix = glm::rotate(matrix, rotation.y, Up);
        matrix = glm::rotate(matrix, rotation.z, Back);
        const glm::vec3 pivot(0.0f, 0.0f, (0.5f - pump.turnPivot) * pump.modelLength);
        matrix = glm::translate(matrix, pivot);
        matrix = glm::rotate(matrix, pump.turn, Up);
        matrix = glm::rotate(matrix, pump.lift, Right);
        matrix = glm::translate(matrix, -pivot);
        return glm::rotate(matrix, pump.tilt, Back);
    }

    glm::vec3 CalculateWeaponViewModelMuzzle(const WeaponViewModel& weaponViewModel)
    {
        return glm::vec3(CalculateWeaponViewModelMatrix(weaponViewModel) * glm::vec4(weaponViewModel.muzzle, 1.0f));
    }

    int CalculateMuzzleFlashMoment(float timeLeft, float duration)
    {
        const float progress = duration > 0.0f ? 1.0f - timeLeft / duration : 0.0f;
        return std::clamp(static_cast<int>(progress * static_cast<float>(MuzzleFlashMomentCount)), 0,
                          MuzzleFlashMomentCount - 1);
    }

    void AddMuzzleFlash(const WeaponViewModel& weaponViewModel, const Effects& effects, const glm::mat4& eyesToWorld,
                        Renderer::SpriteBatch& batch)
    {
        const EffectSettings& settings = effects.settings;
        if (weaponViewModel.flashTimeLeft <= 0.0f)
            return;

        // The part of the sheet: the flash of this shot, at the moment it is now (the rows go down, texture coordinates up).
        const int moment = CalculateMuzzleFlashMoment(weaponViewModel.flashTimeLeft, settings.flashDuration);
        constexpr glm::vec2 PartSize(1.0f / static_cast<float>(MuzzleFlashCount),
                                     1.0f / static_cast<float>(MuzzleFlashMomentCount));
        const glm::vec2 corner(static_cast<float>(weaponViewModel.flashIndex) * PartSize.x,
                               1.0f - static_cast<float>(moment + 1) * PartSize.y);

        // Across the view, turned around its middle; the fire spreads a little from moment to moment.
        const float halfSize = settings.flashHalfSize * (1.0f + 0.12f * static_cast<float>(moment));
        const float cosine = std::cos(weaponViewModel.flashRotation);
        const float sine = std::sin(weaponViewModel.flashRotation);
        const glm::vec3 right(eyesToWorld * glm::vec4(cosine, sine, 0.0f, 0.0f));
        const glm::vec3 up(eyesToWorld * glm::vec4(-sine, cosine, 0.0f, 0.0f));
        const glm::vec3 center(eyesToWorld * glm::vec4(CalculateWeaponViewModelMuzzle(weaponViewModel), 1.0f));

        // Brighter than white: the bloom makes it glow. The last wisps have cooled down.
        const float glow = moment == MuzzleFlashMomentCount - 1 ? 1.0f : settings.flashGlow;
        batch.AddQuad(center, right * halfSize, up * halfSize, glm::vec4(glow, glow, glow, 1.0f),
                      effects.textures.muzzleFlash, Renderer::SpriteBlend::Additive, corner, corner + PartSize);
    }

    std::vector<AxeTrailPoint> CalculateAxeTrail(const WeaponViewModel& weaponViewModel, const Axe& axe)
    {
        const AxeSettings& settings = axe.settings;
        if (weaponViewModel.slot != WeaponSlot::Axe || !settings.isTrailShown || settings.trailDuration <= 0.0f)
            return {};

        // The moment of the swing now (or the one held still in the Axe tab), and the part of the strike the trail
        // covers: from trailDuration ago, but not before the strike started, to now, but not after it ended.
        const int swingIndex = axe.isPreviewing ? axe.previewSwingIndex : axe.swingIndex;
        const float now = axe.isPreviewing ? axe.previewTime : axe.secondsSinceSwing;
        const float strikeStart = settings.windUpDuration;
        const float strikeEnd = strikeStart + settings.strikeDuration;
        const float from = std::max(strikeStart, now - settings.trailDuration);
        const float to = std::min(now, strikeEnd);
        if (to <= from)
            return {};

        // A dozen moments along that part: enough for a smooth arc at any speed of the strike.
        constexpr int PointCount = 12;
        std::vector<AxeTrailPoint> points;
        points.reserve(PointCount);
        for (int index = 0; index < PointCount; ++index)
        {
            const float time = from + (to - from) * static_cast<float>(index) / static_cast<float>(PointCount - 1);
            const glm::mat4 matrix =
                CalculateWeaponViewModelMatrix(weaponViewModel, CalculateAxeSwingPose(settings, swingIndex, time));
            const float age = now - time;
            points.push_back({
                .inner = glm::vec3(matrix * glm::vec4(settings.trailInner, 1.0f)),
                .outer = glm::vec3(matrix * glm::vec4(settings.trailOuter, 1.0f)),
                .opacity = settings.trailOpacity * std::clamp(1.0f - age / settings.trailDuration, 0.0f, 1.0f),
            });
        }
        return points;
    }

    void ShowWeaponSlot(WeaponViewModel& weaponViewModel, WeaponSlot slot)
    {
        const WeaponInHands& weapon = weaponViewModel.slots[static_cast<std::size_t>(slot)];
        weaponViewModel.slot = slot;
        weaponViewModel.model = weapon.model;
        weaponViewModel.offset = weapon.offset;
        weaponViewModel.rotation = weapon.rotation;
        weaponViewModel.verticalFOV = weapon.verticalFOV;
        weaponViewModel.hasHands = weapon.hasHands;
    }

    void SwapWeaponViewModel(WeaponViewModel& weaponViewModel, WeaponSlot slot)
    {
        ShowWeaponSlot(weaponViewModel, slot);
        weaponViewModel.flashTimeLeft = 0.0f;

        // A shot just before the switch leaves the shotgun at the chest with the pump back: the cycle is ended, so the next
        // weapon does not come up turned to the chest (and the pump does not clack in its hands).
        weaponViewModel.pump.secondsSinceShot = PumpAction{}.secondsSinceShot;
        weaponViewModel.pump.progress = 0.0f;
        weaponViewModel.pump.travel = 0.0f;
        weaponViewModel.pump.turn = 0.0f;
        weaponViewModel.pump.lift = 0.0f;
        weaponViewModel.pump.tilt = 0.0f;
    }

    void UpdateWeaponViewModel(const GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio,
                               float deltaTime)
    {
        WeaponViewModel* weaponViewModel = registry.try_get<WeaponViewModel>(state.player);
        if (weaponViewModel == nullptr)
            return;

        // Down, swapped at the bottom, up.
        if (WeaponSwitch* weaponSwitch = registry.try_get<WeaponSwitch>(state.player); weaponSwitch != nullptr)
        {
            if (UpdateWeaponSwitch(*weaponSwitch, deltaTime))
                SwapWeaponViewModel(*weaponViewModel, weaponSwitch->held);
            else
                ShowWeaponSlot(*weaponViewModel, weaponSwitch->held);

            // The swing of the axe, while it is in the hands.
            const Axe* axe = registry.try_get<Axe>(state.player);
            weaponViewModel->swing = AxeSwingPose{};
            if (axe != nullptr && weaponSwitch->held == WeaponSlot::Axe)
                weaponViewModel->swing =
                    axe->isPreviewing ? CalculateAxeSwingPose(axe->settings, axe->previewSwingIndex, axe->previewTime)
                                      : CalculateAxeSwingPose(axe->settings, axe->swingIndex, axe->secondsSinceSwing);
            weaponViewModel->switchDrop = CalculateWeaponSwitchDrop(*weaponSwitch);
        }

        // A new flash is drawn once whole before its time runs.
        if (!std::exchange(weaponViewModel->isFlashNew, false))
            weaponViewModel->flashTimeLeft -= deltaTime;

        // The cycle of a shot (set by the weapon, see PumpAction.h): the pose at the chest and the pump now, and the sound of
        // the pump, started so that its first clack comes when the pump reaches the back.
        if (const Weapon* weapon = registry.try_get<Weapon>(state.player); weapon != nullptr)
        {
            const PumpActionSettings& settings = weapon->settings.pumpAction;
            PumpAction& pump = weaponViewModel->pump;
            const float previous = pump.secondsSinceShot;
            pump.secondsSinceShot += deltaTime;
            const float soundStart = CalculatePumpStartTime(settings) + settings.backDuration - PumpSoundBackClackTime;
            if (previous < soundStart && pump.secondsSinceShot >= soundStart)
                audio.Play(weapon->pumpSound);

            // At the back the spent shell flies out of the window.
            const float backTime = CalculatePumpStartTime(settings) + settings.backDuration;
            if (previous < backTime && pump.secondsSinceShot >= backTime)
                pump.isShellEjectRequested = true;

            // To the chest means towards the middle of the body: to the left (positive angles), the weapon is held on the
            // right.
            const float pose = CalculateChestPose(settings, pump.secondsSinceShot);
            pump.progress = CalculatePumpProgress(settings, pump.secondsSinceShot);
            pump.travel = pump.progress * settings.travel;
            pump.turn = pose * settings.turnAngle;
            pump.lift = pose * settings.liftAngle;
            pump.turnPivot = settings.turnPivot;
            pump.tilt = pose * settings.tiltAngle;
        }

        const Physics::CharacterBody& body = registry.get<Physics::CharacterBody>(state.player);
        const WeaponViewModelMotionInput input{
            .horizontalSpeed = glm::length(glm::vec2(body.velocity.x, body.velocity.z)),
            .maxSpeed = state.movementSettings.maxSpeed,
            .isOnGround = body.isOnGround,
            .verticalSpeed = body.velocity.y,
            .look = registry.get<LookAngles>(state.player),
        };
        UpdateWeaponViewModelMotion(weaponViewModel->motion, weaponViewModel->motionSettings, input, deltaTime);
    }
}
