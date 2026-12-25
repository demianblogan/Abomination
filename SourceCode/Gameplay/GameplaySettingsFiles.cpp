#include "Gameplay/GameplaySettingsFiles.h"

#include "Core/Files/SettingsFile.h"
#include "Gameplay/GameplayState.h"
#include "Gameplay/Player/DamageReaction.h"
#include "Gameplay/Player/LandingDip.h"
#include "Gameplay/Weapons/Axe.h"
#include "Gameplay/Weapons/ViewRecoil.h"
#include "Gameplay/Weapons/Weapon.h"
#include "Gameplay/Weapons/WeaponViewModel.h"

#include <entt/entt.hpp>

#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>

namespace Abomination::Gameplay
{
    namespace
    {
        constexpr std::array<std::string_view, WeaponSlotCount> WeaponSlotSettingsNames = {"axe", "shotgun"};

        // A hit marker of the crosshair, its names starting with prefix ("hit_marker.color").
        void BindHitMarker(Core::SettingsFile& file, const std::string& prefix, HitMarkerSettings& marker)
        {
            file.Bind(prefix + ".color", marker.color);
            file.Bind(prefix + ".line_length", marker.lineLength);
            file.Bind(prefix + ".start_gap", marker.startGap);
            file.Bind(prefix + ".travel", marker.travelDistance);
            file.Bind(prefix + ".duration", marker.duration);
            file.Bind(prefix + ".thickness", marker.thickness);
        }
    }

    void BindPlayerSettings(Core::SettingsFile& file, GameplayState& gameplay, entt::registry& registry)
    {
        // Movement.
        Physics::MovementSettings& movement = gameplay.movementSettings;
        file.Bind("movement.max_speed", movement.maxSpeed);
        file.Bind("movement.ground_acceleration", movement.groundAcceleration);
        file.Bind("movement.friction", movement.friction);
        file.Bind("movement.stop_speed", movement.stopSpeed);
        file.Bind("movement.step_height", movement.stepHeight);
        file.Bind("movement.jump_speed", movement.jumpSpeed);
        file.Bind("movement.air_acceleration", movement.airAcceleration);
        file.Bind("movement.max_air_wish_speed", movement.maxAirWishSpeed);
        LandingDip& landingDip = registry.get<LandingDip>(gameplay.player);
        file.Bind("landing_dip.kick_per_fall_speed", landingDip.kickPerFallSpeed);
        file.Bind("landing_dip.spring_stiffness", landingDip.springStiffness);

        // The gamepad.
        for (std::size_t event = 0; event < VibrationEventCount; ++event)
            file.Bind(std::format("vibration.{}", VibrationEventSettingsNames[event]), gameplay.vibration.strengths[event]);
        StickLookSettings& stick = gameplay.stickLook.settings;
        file.BindDegrees("stick.turn_speed", stick.yawSpeed);
        file.BindDegrees("stick.pitch_speed", stick.pitchSpeed);
        file.Bind("stick.curve", stick.exponent);
        file.Bind("stick.boost", stick.boost);
        file.Bind("stick.boost_delay", stick.boostDelay);
        file.Bind("stick.boost_duration", stick.boostDuration);
        AimAssistSettings& aim = gameplay.aimAssist.settings;
        file.BindDegrees("aim_assist.margin", aim.margin);
        file.Bind("aim_assist.range", aim.range);
        file.Bind("aim_assist.slowdown", aim.slowdown);
        file.Bind("aim_assist.follow", aim.follow);
        file.BindDegrees("aim_assist.maximum_follow_speed", aim.maximumFollowSpeed);

        // How a blow shakes the player.
        DamageReaction& reaction = registry.get<DamageReaction>(gameplay.player);
        file.Bind("damage.punch_kick", reaction.punchKick);
        file.Bind("damage.punch_stiffness", reaction.punchStiffness);
        file.Bind("damage.muffle_full_damage", reaction.muffleFullDamage);
        file.Bind("damage.muffle_duration", reaction.muffleDuration);
        file.Bind("damage.low_health", reaction.lowHealth);

        // The shot and the pump.
        Weapon& weapon = registry.get<Weapon>(gameplay.player);
        WeaponSettings& shot = weapon.settings;
        file.Bind("shot.pellet_count", shot.pelletCount);
        file.BindDegrees("shot.spread", shot.spreadAngle);
        file.Bind("shot.range", shot.range);
        file.Bind("shot.damage_per_pellet", shot.damagePerPellet);
        file.Bind("shot.knockback_per_pellet", shot.knockbackPerPellet);
        PumpActionSettings& pump = shot.pumpAction;
        file.Bind("pump.recoil_duration", pump.recoilDuration);
        file.Bind("pump.raise_duration", pump.raiseDuration);
        file.Bind("pump.back_duration", pump.backDuration);
        file.Bind("pump.hold_duration", pump.holdDuration);
        file.Bind("pump.forward_duration", pump.forwardDuration);
        file.Bind("pump.lower_duration", pump.lowerDuration);
        file.Bind("pump.travel", pump.travel);
        file.BindDegrees("pump.turn", pump.turnAngle);
        file.BindDegrees("pump.lift", pump.liftAngle);
        file.Bind("pump.turn_pivot", pump.turnPivot);
        file.BindDegrees("pump.tilt", pump.tiltAngle);

        // The crosshair.
        CrosshairSettings& crosshair = weapon.crosshair;
        file.Bind("crosshair.color", crosshair.color);
        file.Bind("crosshair.circle_thickness", crosshair.circleThickness);
        file.Bind("crosshair.dot_radius", crosshair.dotRadius);
        file.Bind("crosshair.axe_ring_radius", crosshair.axeRingRadius);
        file.Bind("crosshair.pulse_kick", crosshair.pulseKick);
        file.Bind("crosshair.pulse_stiffness", crosshair.pulseStiffness);
        file.Bind("crosshair.corner_length", crosshair.cornerLength);
        file.Bind("crosshair.corner_thickness", crosshair.cornerThickness);
        file.BindDegrees("crosshair.corner_angle", crosshair.cornerAngle);
        file.Bind("crosshair.outline_color", crosshair.outlineColor);
        file.Bind("crosshair.outline_thickness", crosshair.outlineThickness);
        file.Bind("crosshair.pellet_hit_color", crosshair.pelletHitColor);
        file.Bind("crosshair.pellet_hit_radius", crosshair.pelletHitRadius);
        file.Bind("crosshair.pellet_hit_duration", crosshair.pelletHitDuration);
        file.Bind("crosshair.kill_kick", crosshair.killKick);
        file.Bind("crosshair.kill_stiffness", crosshair.killStiffness);
        BindHitMarker(file, "hit_marker", crosshair.hitMarker);
        BindHitMarker(file, "kill_marker", crosshair.killMarker);

        // The recoil: of the view, and of the weapon in the hands.
        ViewRecoil& viewRecoil = registry.get<ViewRecoil>(gameplay.player);
        file.Bind("recoil.view_kick", viewRecoil.kick);
        file.Bind("recoil.view_stiffness", viewRecoil.springStiffness);
        WeaponViewModel& viewModel = registry.get<WeaponViewModel>(gameplay.player);
        WeaponViewModelMotionSettings& motion = viewModel.motionSettings;
        file.Bind("recoil.kick_back", motion.recoilKickBack);
        file.Bind("recoil.kick_up", motion.recoilKickUp);
        file.Bind("recoil.weapon_stiffness", motion.recoilStiffness);

        // The axe: its blow, the timing and the poses of its two swings (angles in degrees).
        if (Axe* axe = registry.try_get<Axe>(gameplay.player); axe != nullptr)
        {
            AxeSettings& settings = axe->settings;
            file.Bind("axe.reach", settings.reach);
            file.BindDegrees("axe.arc_half_angle", settings.arcHalfAngle);
            file.BindDegrees("axe.vertical_half_angle", settings.verticalHalfAngle);
            file.Bind("axe.damage", settings.damage);
            file.Bind("axe.wind_up_duration", settings.windUpDuration);
            file.Bind("axe.strike_duration", settings.strikeDuration);
            file.Bind("axe.hold_duration", settings.holdDuration);
            file.Bind("axe.recover_duration", settings.recoverDuration);
            file.Bind("axe.trail.is_shown", settings.isTrailShown);
            file.Bind("axe.trail.inner", settings.trailInner);
            file.Bind("axe.trail.outer", settings.trailOuter);
            file.Bind("axe.trail.duration", settings.trailDuration);
            file.Bind("axe.trail.opacity", settings.trailOpacity);
            for (std::size_t index = 0; index < settings.swings.size(); ++index)
            {
                const auto bindPose = [&file](const std::string& prefix, AxeSwingPose& pose)
                {
                    file.Bind(prefix + ".offset", pose.offset);
                    file.BindDegrees(prefix + ".rotation_x", pose.rotation.x);
                    file.BindDegrees(prefix + ".rotation_y", pose.rotation.y);
                    file.BindDegrees(prefix + ".rotation_z", pose.rotation.z);
                };
                const std::string prefix = std::format("axe.swing{}", index + 1);
                bindPose(prefix + ".wind_up", settings.swings[index].windUp);
                bindPose(prefix + ".strike", settings.swings[index].strike);
            }
        }

        // The weapon in the hands: where it is held (meters from the eyes) and how it moves.
        file.Bind("in_hands.muzzle", viewModel.muzzle);
        // Every weapon held its own way: in_hands.axe.offset, in_hands.shotgun.offset, ...
        for (std::size_t index = 0; index < WeaponSlotCount; ++index)
        {
            WeaponInHands& inHands = viewModel.slots[index];
            const std::string prefix = "in_hands." + std::string(WeaponSlotSettingsNames[index]) + ".";
            file.Bind(prefix + "offset", inHands.offset);
            file.BindDegrees(prefix + "rotation_x", inHands.rotation.x);
            file.BindDegrees(prefix + "rotation_y", inHands.rotation.y);
            file.BindDegrees(prefix + "rotation_z", inHands.rotation.z);
            file.BindDegrees(prefix + "vertical_fov", inHands.verticalFOV);
        }
        file.Bind("in_hands.idle_amount", motion.idleAmount);
        file.Bind("in_hands.idle_breath_duration", motion.idleBreathDuration);
        file.Bind("in_hands.bob_amount", motion.bobAmount);
        file.Bind("in_hands.bob_stride_length", motion.bobStrideLength);
        file.Bind("in_hands.sway_amount", motion.swayAmount);
        file.Bind("in_hands.sway_maximum", motion.swayMaximum);
        file.Bind("in_hands.sway_return_rate", motion.swayReturnRate);
        file.Bind("in_hands.jump_kick", motion.jumpKick);
        file.Bind("in_hands.landing_kick_per_fall_speed", motion.landingKickPerFallSpeed);
        file.Bind("in_hands.spring_stiffness", motion.springStiffness);
    }

    void BindEnemySettings(Core::SettingsFile& file, GameplayState& gameplay)
    {
        DogSettings& dog = gameplay.dogSettings;

        // Senses.
        file.Bind("dog.sight_range", dog.sightRange);
        file.BindDegrees("dog.field_of_view", dog.fieldOfView);
        file.Bind("dog.sense_radius", dog.senseRadius);
        file.Bind("dog.hearing_range", dog.hearingRange);
        file.Bind("dog.lose_distance", dog.loseDistance);

        // Moving.
        file.Bind("dog.walk_speed", dog.walkSpeed);
        file.Bind("dog.walk_animation_speed", dog.walkAnimationSpeed);
        file.Bind("dog.run_speed", dog.runSpeed);
        file.Bind("dog.run_animation_speed", dog.runAnimationSpeed);
        file.BindDegrees("dog.turn_speed", dog.turnSpeed);
        file.BindDegrees("dog.run_turn_speed", dog.runTurnSpeed);
        file.Bind("dog.patrol_radius", dog.patrolRadius);
        file.Bind("dog.idle_time_minimum", dog.idleTimeMinimum);
        file.Bind("dog.idle_time_maximum", dog.idleTimeMaximum);
        file.Bind("dog.patrol_time", dog.patrolTime);
        file.Bind("dog.bark_interval_minimum", dog.barkIntervalMinimum);
        file.Bind("dog.bark_interval_maximum", dog.barkIntervalMaximum);

        // Attack.
        file.Bind("dog.damage", dog.damage);
        file.Bind("dog.push", dog.push);
        file.Bind("dog.bite_reach", dog.biteReach);
        file.Bind("dog.attack_height_difference", dog.attackHeightDifference);
        file.Bind("dog.leap_range", dog.leapRange);
        file.Bind("dog.leap_takeoff_time", dog.leapTakeoffTime);
        file.Bind("dog.leap_height", dog.leapHeight);
        file.Bind("dog.leap_speed_maximum", dog.leapSpeedMaximum);
        file.Bind("dog.leap_lead", dog.leapLead);
        file.Bind("dog.leap_recovery_time", dog.leapRecoveryTime);
        file.Bind("dog.leap_interval_minimum", dog.leapIntervalMinimum);
        file.Bind("dog.leap_interval_maximum", dog.leapIntervalMaximum);
        file.Bind("dog.stand_off_distance", dog.standOffDistance);
        file.Bind("dog.jump_up_height", dog.jumpUpHeight);

        // Ground.
        file.Bind("dog.avoids_ledges", dog.avoidsLedges);
        file.Bind("dog.fits_to_ground", dog.fitsToGround);
        file.Bind("dog.paw_distance", dog.pawDistance);
        file.BindDegrees("dog.maximum_tilt", dog.maximumTilt);
        file.Bind("dog.height_follow_speed", dog.heightFollowSpeed);
        file.BindDegrees("dog.tilt_follow_speed", dog.tiltFollowSpeed);

        // What stays of the dead.
        file.Bind("bodies.maximum", gameplay.maximumCorpses);
        CorpseSettings& corpse = gameplay.corpseSettings;
        file.Bind("bodies.pellet_push", corpse.pelletPush);
        file.Bind("bodies.axe_push", corpse.axePush);
        file.Bind("bodies.push_reach", corpse.pushReach);
        file.Bind("bodies.lift", corpse.lift);
        file.Bind("bodies.friction", corpse.ragdoll.friction);
        file.Bind("bodies.damping", corpse.ragdoll.damping);
        file.Bind("bodies.joint_damping", corpse.ragdoll.jointDamping);
        file.Bind("bodies.joint_stiffness", corpse.ragdoll.jointStiffness);
        file.Bind("gibs.burst_damage", gameplay.gibs.settings.burstDamage);
        file.Bind("gibs.burst_distance", gameplay.gibs.settings.burstDistance);
        file.Bind("gibs.speed", gameplay.gibs.settings.speed);
        file.Bind("gibs.shot_speed", gameplay.gibs.settings.shotSpeed);
        file.Bind("gibs.up_speed", gameplay.gibs.settings.upSpeed);
        file.Bind("gibs.spin_speed", gameplay.gibs.settings.spinSpeed);
        file.Bind("gibs.bounce", gameplay.gibs.settings.bounce);
        file.Bind("gibs.slide", gameplay.gibs.settings.slide);
        file.Bind("gibs.maximum_groups", gameplay.gibs.settings.maximumGroups);
    }

    void BindWorldSettings(Core::SettingsFile& file, GameplayState& gameplay)
    {
        file.Bind("gravity", gameplay.physicsSettings.gravity);

        // The effects of shots: what flies off a wall and a character, the flash and the light at the muzzle, the marks.
        EffectSettings& effects = gameplay.effects.settings;
        file.Bind("sparks.count", effects.sparkCount);
        file.Bind("sparks.speed", effects.sparkSpeed);
        file.Bind("sparks.lifetime", effects.sparkLifetime);
        file.Bind("sparks.half_size", effects.sparkHalfSize);
        file.Bind("dust.count", effects.dustCount);
        file.Bind("dust.speed", effects.dustSpeed);
        file.Bind("dust.lifetime", effects.dustLifetime);
        file.Bind("dust.half_size", effects.dustHalfSize);
        BloodSettings& blood = gameplay.effects.blood.settings;
        file.Bind("blood.drop_count", blood.dropCount);
        file.Bind("blood.speed", blood.speed);
        file.Bind("blood.size", blood.size);
        file.Bind("blood.stain_chance", blood.stainChance);
        file.Bind("blood.maximum_stains", blood.maximumStainCount);
        file.Bind("blood.flesh_distance", blood.fleshDistance);
        file.Bind("muzzle.flash_duration", effects.flashDuration);
        file.Bind("muzzle.flash_half_size", effects.flashHalfSize);
        file.Bind("muzzle.flash_glow", effects.flashGlow);
        file.Bind("muzzle.smoke_count", effects.smokeCount);
        file.Bind("muzzle.smoke_lifetime", effects.smokeLifetime);
        file.Bind("muzzle.smoke_half_size", effects.smokeHalfSize);
        file.Bind("muzzle.light_intensity", effects.flashLightIntensity);
        file.Bind("muzzle.light_range", effects.flashLightRange);
        file.Bind("muzzle.light_duration", effects.flashLightDuration);
        file.Bind("muzzle.light_color", effects.flashLightColor);
        file.Bind("marks.half_size", effects.markHalfSize);
        file.Bind("marks.maximum", effects.maximumMarkCount);

        // The wisps of fog the wind carries over the ground.
        FogWispSettings& wisps = gameplay.fogWisps.settings;
        file.Bind("fog_wisps.count", wisps.count);
        file.Bind("fog_wisps.radius", wisps.radius);
        file.Bind("fog_wisps.opacity", wisps.opacity);
        file.Bind("fog_wisps.brightness", wisps.brightness);
        file.Bind("fog_wisps.smallest_reach", wisps.smallestReach.x);
        file.Bind("fog_wisps.smallest_height", wisps.smallestReach.y);
        file.Bind("fog_wisps.largest_reach", wisps.largestReach.x);
        file.Bind("fog_wisps.largest_height", wisps.largestReach.y);
        file.Bind("fog_wisps.speed", wisps.speed);
        file.Bind("fog_wisps.shortest_life", wisps.shortestLife);
        file.Bind("fog_wisps.longest_life", wisps.longestLife);
        file.Bind("fog_wisps.fade_time", wisps.fadeTime);

        // The leaves and twigs it lifts.
        WindLitterSettings& litter = gameplay.windLitter.settings;
        file.Bind("litter.count", litter.count);
        file.Bind("litter.radius", litter.radius);
        file.Bind("litter.smallest_half_size", litter.smallestHalfSize);
        file.Bind("litter.largest_half_size", litter.largestHalfSize);
        file.Bind("litter.brightness", litter.brightness);
        file.Bind("litter.lift_rate", litter.liftRate);
        file.Bind("litter.wind_speed", litter.windSpeed);
        file.Bind("litter.sink_speed", litter.sinkSpeed);
        file.Bind("litter.fall_rate", litter.fallRate);

        // The crows far away.
        CrowSettings& crows = gameplay.crows.settings;
        file.Bind("crows.count", crows.count);
        file.Bind("crows.lowest_height", crows.lowestHeight);
        file.Bind("crows.highest_height", crows.highestHeight);
        file.Bind("crows.smallest_circle", crows.smallestCircle);
        file.Bind("crows.largest_circle", crows.largestCircle);
        file.Bind("crows.speed", crows.speed);
        file.Bind("crows.shortest_pause", crows.shortestPause);
        file.Bind("crows.longest_pause", crows.longestPause);
        file.Bind("crows.largest_group", crows.largestGroup);
        file.Bind("crows.passing_distance", crows.passingDistance);
        file.Bind("crows.passing_lowest_height", crows.passingLowestHeight);
        file.Bind("crows.passing_highest_height", crows.passingHighestHeight);
        file.Bind("crows.passing_speed", crows.passingSpeed);
        file.Bind("crows.stroke_rate", crows.strokeRate);
        file.Bind("crows.size", crows.size);

        // The spent shells: how they fly out of the window, bounce, sound and smoke.
        ShellSettings& shells = gameplay.shells.settings;
        file.Bind("shells.side_speed", shells.sideSpeed);
        file.Bind("shells.up_speed", shells.upSpeed);
        file.Bind("shells.back_speed", shells.backSpeed);
        file.Bind("shells.speed_variation", shells.speedVariation);
        file.BindDegrees("shells.spin_speed", shells.spinSpeed);
        file.Bind("shells.window_offset", shells.windowOffset);
        file.Bind("shells.bounce", shells.bounce);
        file.Bind("shells.slide", shells.slide);
        file.Bind("shells.rest_speed", shells.restSpeed);
        file.Bind("shells.maximum", shells.maximumCount);
        file.Bind("shells.sound_speed", shells.soundSpeed);
        file.Bind("shells.full_volume_speed", shells.fullVolumeSpeed);
        file.Bind("shells.sound_fade_out", shells.soundFadeOut);
        file.Bind("shells.window_smoke_count", shells.windowSmokeCount);
        file.Bind("shells.window_smoke_lifetime", shells.windowSmokeLifetime);
        file.Bind("shells.window_smoke_half_size", shells.windowSmokeHalfSize);
        file.Bind("shells.trail_duration", shells.trailDuration);
        file.Bind("shells.trail_interval", shells.trailInterval);
        file.Bind("shells.trail_lifetime", shells.trailLifetime);
        file.Bind("shells.trail_half_size", shells.trailHalfSize);
    }
}
