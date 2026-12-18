#include "UI/Windows/WeaponTabs.h"

#include "Gameplay/Weapons/Axe.h"
#include "Gameplay/Weapons/ViewRecoil.h"
#include "Gameplay/Weapons/Weapon.h"
#include "Gameplay/Weapons/WeaponViewModel.h"
#include "UI/UIScale.h"
#include "UI/Widgets.h"

#include <imgui.h>

#include <glm/trigonometric.hpp>

#include <cmath>
#include <cstddef>
#include <format>
#include <string>

namespace Abomination::UI
{
    namespace
    {
        // The sliders of one kind of hit marker. PushID keeps the equal labels of the hit and the kill marker apart for
        // ImGui, which makes the ID of an item from its label.
        void DrawHitMarkerSettings(const char* title, Gameplay::HitMarkerSettings& marker)
        {
            ImGui::SeparatorText(title);
            ImGui::PushID(title);

            ImGui::ColorEdit4("Color", &marker.color.r, ImGuiColorEditFlags_NoInputs);
            DrawSlider("Line length", marker.lineLength, 1.0f, 30.0f, "%.1f px");
            DrawSlider("Gap from circle", marker.startGap, -20.0f, 30.0f, "%.1f px",
                       "Where the lines start, from the circle. Negative: inside it.");
            DrawSlider("Travel", marker.travelDistance, -30.0f, 30.0f, "%.1f px",
                       "How far the lines move while they fade. Positive: outwards, negative: inwards.");
            DrawSlider("Duration", marker.duration, 0.05f, 1.0f, "%.2f s");
            DrawSlider("Thickness", marker.thickness, 0.5f, 6.0f, "%.1f px");

            ImGui::PopID();
        }

        void DrawShotTab(Gameplay::Weapon& weapon)
        {
            Gameplay::WeaponSettings& settings = weapon.settings;

            // The kind of ammunition the weapon uses; the HUD shows its icon and count. Until there are more weapons
            // (0.7), switching it is the way to see every ammunition icon in the HUD.
            int ammoType = static_cast<int>(settings.ammoType);
            for (std::size_t index = 0; index < Gameplay::AmmoTypeNames.size(); ++index)
            {
                if (index > 0)
                    ImGui::SameLine();
                ImGui::RadioButton(Gameplay::AmmoTypeNames[index].data(), &ammoType, static_cast<int>(index));
            }
            settings.ammoType = static_cast<Gameplay::AmmoType>(ammoType);
            ImGui::SetItemTooltip("The ammunition the weapon uses (to try the icons of the HUD).");

            DrawIntSlider("Pellets", settings.pelletCount, 1, 20, "How many pellets one shot sends.");
            DrawDegreeSlider("Spread", settings.spreadAngle, 0.0f, 15.0f, "%.1f deg",
                             "How far a pellet may fly off the middle of the screen (half the angle of the cone).\n"
                             "Smaller: a tighter group that hits farther away.");

            // How wide the pellets spread at 10 m, to picture the spread angle.
            const float widthAtTenMeters = 2.0f * 10.0f * std::tan(settings.spreadAngle);
            ImGui::Text("Group at 10 m:  %.2f m wide", widthAtTenMeters);

            DrawSlider("Range", settings.range, 5.0f, 200.0f, "%.0f m", "Pellets fly this far and hit nothing beyond it.");
            DrawSlider("Damage per pellet", settings.damagePerPellet, 0.0f, 50.0f, "%.1f",
                       "Health one pellet takes. A dog has 90.");
            DrawSlider("Knockback per pellet", settings.knockbackPerPellet, 0.0f, 5.0f, "%.2f m/s",
                       "How hard one pellet pushes what it hits away from the shooter.");

            // The cycle of a shot sets the rhythm: holding Fire shoots again when the pump is forward again.
            Gameplay::PumpActionSettings& pump = settings.pumpAction;
            ImGui::SeparatorText("Shot cycle");
            ImGui::Text("Time between shots: %.2f s", Gameplay::CalculateShotCycleDuration(pump));
            DrawSlider("Recoil time", pump.recoilDuration, 0.0f, 1.0f, "%.2f s",
                       "From the shot until the weapon is brought to the chest: the recoil plays out first.");
            DrawSlider("To the chest", pump.raiseDuration, 0.02f, 0.5f, "%.2f s",
                       "How long the weapon takes to turn and tilt to the chest.");
            DrawSlider("Pump back", pump.backDuration, 0.02f, 0.5f, "%.2f s", "How long the pump takes to go back.");
            DrawSlider("Pump hold", pump.holdDuration, 0.0f, 0.3f, "%.2f s", "How long it stays at the back.");
            DrawSlider("Pump forward", pump.forwardDuration, 0.02f, 0.5f, "%.2f s", "How long it takes to come forward.");
            DrawSlider("Back to aim", pump.lowerDuration, 0.02f, 0.5f, "%.2f s",
                       "How long the weapon takes to come back from the chest.");
            DrawCentimeterSlider("Pump travel", pump.travel, 0.0f, 15.0f, "How far the pump goes back along the barrel.");
            DrawDegreeSlider("Turn", pump.turnAngle, 0.0f, 60.0f, "%.0f deg",
                             "How far the barrel swings across towards the body, around the stock.");
            DrawDegreeSlider("Lift", pump.liftAngle, 0.0f, 20.0f, "%.1f deg",
                             "How far the barrel turns up, around the stock.");
            DrawSlider("Turn point", pump.turnPivot, 0.0f, 1.0f, "%.2f",
                       "Where the turn and the lift go around: 0 the end of the stock, 0.5 the middle, 1 the muzzle.");
            DrawDegreeSlider("Tilt", pump.tiltAngle, 0.0f, 90.0f, "%.0f deg",
                             "How far the weapon tilts on its side towards the body, around its barrel.");

            ImGui::Checkbox("Show pellet lines", &weapon.areShotLinesVisible);
            ImGui::SetItemTooltip("Lines of the pellets of the last shot for 2 seconds: yellow where they hit a character,\n"
                                  "red with a box where they hit a wall, gray where they flew into nothing. Best seen from\n"
                                  "the free-fly camera (F2).");

            ImGui::Separator();
            if (ImGui::Button("Reset"))
                settings = Gameplay::WeaponSettings{};
        }

        void DrawCrosshairTab(Gameplay::CrosshairSettings& crosshair)
        {
            ImGui::ColorEdit4("Crosshair color", &crosshair.color.r, ImGuiColorEditFlags_NoInputs);
            ImGui::ColorEdit4("Outline color", &crosshair.outlineColor.r, ImGuiColorEditFlags_NoInputs);
            DrawSlider("Outline", crosshair.outlineThickness, 0.0f, 3.0f, "%.1f px",
                       "The dark edge around the dot, the corners and the pellet dots. 0: none.");
            DrawSlider("Dot radius", crosshair.dotRadius, 0.0f, 5.0f, "%.1f px");

            ImGui::SeparatorText("Shotgun");
            DrawSlider("Corner length", crosshair.cornerLength, 2.0f, 30.0f, "%.1f px",
                       "One arm of a corner mark. The marks sit on the diagonals of the spread: every pellet lands "
                       "between them.");
            DrawSlider("Corner thickness", crosshair.cornerThickness, 0.5f, 6.0f, "%.1f px");
            DrawDegreeSlider("Corner angle", crosshair.cornerAngle, 60.0f, 170.0f, "%.0f deg",
                             "The angle between the two arms of a corner mark.");
            DrawSlider("Pulse kick", crosshair.pulseKick, 0.0f, 20.0f, "%.1f",
                       "How much a shot spreads the corners for a moment. 0 turns the pulse off.");
            DrawSlider("Pulse stiffness", crosshair.pulseStiffness, 20.0f, 800.0f, "%.0f",
                       "How fast the corners come back. Bigger: quicker and smaller.");
            ImGui::ColorEdit4("Pellet hit color", &crosshair.pelletHitColor.r, ImGuiColorEditFlags_NoInputs);
            DrawSlider("Pellet hit radius", crosshair.pelletHitRadius, 0.5f, 6.0f, "%.1f px",
                       "A dot where a pellet that hit flew.");
            DrawSlider("Pellet hit time", crosshair.pelletHitDuration, 0.05f, 2.0f, "%.2f s",
                       "How long the dots of the pellets that hit take to fade out.");
            DrawSlider("Kill kick", crosshair.killKick, 0.0f, 1500.0f, "%.0f px/s",
                       "How hard a kill throws the corners out.");
            DrawSlider("Kill stiffness", crosshair.killStiffness, 20.0f, 1000.0f, "%.0f",
                       "How fast the corners come back after a kill. Bigger: quicker and smaller.");

            ImGui::SeparatorText("Axe");
            DrawSlider("Axe ring radius", crosshair.axeRingRadius, 2.0f, 30.0f, "%.1f px",
                       "The ring around the dot while a dog is within reach of a blow.");
            DrawSlider("Ring thickness", crosshair.circleThickness, 0.5f, 5.0f, "%.1f px");

            DrawHitMarkerSettings("Axe hit marker", crosshair.hitMarker);
            DrawHitMarkerSettings("Axe kill marker", crosshair.killMarker);

            ImGui::Separator();
            if (ImGui::Button("Reset"))
                crosshair = Gameplay::CrosshairSettings{};
        }

        void DrawRecoilTab(Gameplay::ViewRecoil& viewRecoil, Gameplay::WeaponViewModelMotionSettings& motion)
        {
            ImGui::SeparatorText("View");
            DrawSlider("View kick", viewRecoil.kick, 0.0f, 2.0f, "%.2f",
                       "How hard a shot jerks the view up. Only the picture moves: the aim stays.");
            DrawSlider("View stiffness", viewRecoil.springStiffness, 20.0f, 500.0f, "%.0f",
                       "How fast the view comes back down. Bigger: quicker and smaller kicks.");

            ImGui::SeparatorText("Weapon in the hands");
            DrawSlider("Kick back", motion.recoilKickBack, 0.0f, 5.0f, "%.2f m/s",
                       "How hard a shot pushes the weapon back towards the eyes.");
            DrawSlider("Kick up", motion.recoilKickUp, 0.0f, 5.0f, "%.2f rad/s", "How hard a shot turns the muzzle up.");
            DrawSlider("Weapon stiffness", motion.recoilStiffness, 20.0f, 500.0f, "%.0f",
                       "How fast the weapon comes back. Bigger: quicker and smaller kicks.");

            ImGui::Separator();
            if (ImGui::Button("Reset"))
            {
                const Gameplay::ViewRecoil recoilDefaults;
                viewRecoil.kick = recoilDefaults.kick;
                viewRecoil.springStiffness = recoilDefaults.springStiffness;

                const Gameplay::WeaponViewModelMotionSettings motionDefaults;
                motion.recoilKickBack = motionDefaults.recoilKickBack;
                motion.recoilKickUp = motionDefaults.recoilKickUp;
                motion.recoilStiffness = motionDefaults.recoilStiffness;
            }
        }

        // One pose of a swing: where the axe is moved and how it is turned, relative to where it is held.
        void DrawAxeSwingPose(const char* title, Gameplay::AxeSwingPose& pose)
        {
            ImGui::SeparatorText(title);
            ImGui::PushID(title);
            DrawCentimeterSlider("Right", pose.offset.x, -60.0f, 60.0f);
            DrawCentimeterSlider("Up", pose.offset.y, -60.0f, 60.0f);
            DrawCentimeterSlider("Back", pose.offset.z, -60.0f, 60.0f, "Negative: forward, away from the eyes.");
            DrawDegreeSlider("Head back", pose.rotation.x, -180.0f, 180.0f, "%.0f deg",
                             "Around the axis to the right of the eyes: positive tips the head back, negative forward.");
            DrawDegreeSlider("To the left", pose.rotation.y, -180.0f, 180.0f, "%.0f deg",
                             "Around the axis up: positive turns the axe to the left.");
            DrawDegreeSlider("Lean left", pose.rotation.z, -180.0f, 180.0f, "%.0f deg",
                             "Around the axis of the view: positive leans the top to the left (counter-clockwise).");
            ImGui::PopID();
        }

        void DrawAxeTab(Gameplay::Axe& axe)
        {
            Gameplay::AxeSettings& settings = axe.settings;

            ImGui::SeparatorText("Blow");
            DrawSlider("Reach", settings.reach, 0.5f, 3.0f, "%.2f m",
                       "How far the axe reaches: from the eyes to the nearest point of what it hits.");
            DrawDegreeSlider("Arc to the sides", settings.arcHalfAngle, 5.0f, 90.0f, "%.0f deg",
                             "How far to the side of where the player looks a blow still hits (half the arc).");
            DrawDegreeSlider("Arc up and down", settings.verticalHalfAngle, 5.0f, 90.0f, "%.0f deg",
                             "How far above or below where the player looks a blow still hits (a dog at the feet).");
            DrawSlider("Damage", settings.damage, 1.0f, 100.0f, "%.0f", "A dog has 90 health: 50 kills it in 2 blows.");

            ImGui::SeparatorText("Timing");
            DrawSlider("Wind up", settings.windUpDuration, 0.02f, 0.6f, "%.2f s", "Drawing the axe back.");
            DrawSlider("Strike", settings.strikeDuration, 0.02f, 0.6f, "%.2f s", "The blow; it hits halfway through.");
            DrawSlider("Hold", settings.holdDuration, 0.0f, 0.6f, "%.2f s", "At the end of the blow.");
            DrawSlider("Recover", settings.recoverDuration, 0.02f, 1.0f, "%.2f s",
                       "Coming back to where the axe is held; the next swing starts after it.");
            ImGui::Text("Whole swing: %.2f s", Gameplay::CalculateAxeSwingDuration(settings));

            // The trail behind the blade while it strikes: the line of the edge it is left by, along the axe (its head
            // forward, so negative) and up from its middle; both ends at the same height.
            ImGui::SeparatorText("Trail");
            ImGui::Checkbox("Show the trail", &settings.isTrailShown);
            DrawSlider("Lasts", settings.trailDuration, 0.02f, 0.4f, "%.2f s", "How long a piece of the trail stays.");
            DrawSlider("Opacity", settings.trailOpacity, 0.0f, 1.0f, "%.2f", "Where the trail is new, at the end of the edge.");
            DrawCentimeterSlider("Edge near end", settings.trailInner.z, -30.0f, 30.0f,
                                 "The end of the edge towards the handle, along the axe (negative: towards the head).");
            DrawCentimeterSlider("Edge far end", settings.trailOuter.z, -30.0f, 30.0f,
                                 "The end of the edge at the tip of the head, along the axe.");
            if (DrawCentimeterSlider("Edge height", settings.trailInner.y, -15.0f, 15.0f, "Up from the middle of the axe."))
                settings.trailOuter.y = settings.trailInner.y;

            // The axe stopped at one moment of a swing, to set its poses while looking at it.
            ImGui::SeparatorText("Preview");
            ImGui::Checkbox("Hold the axe still at", &axe.isPreviewing);
            ImGui::SetItemTooltip("The axe in the hands stays at this moment of the swing\n"
                                  "(it still hits when Fire is pressed).");
            ImGui::RadioButton("Swing 1", &axe.previewSwingIndex, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Swing 2", &axe.previewSwingIndex, 1);
            DrawSlider("Moment", axe.previewTime, 0.0f, Gameplay::CalculateAxeSwingDuration(settings), "%.2f s");

            for (std::size_t index = 0; index < settings.swings.size(); ++index)
            {
                ImGui::PushID(static_cast<int>(index));
                const std::string title = std::format("Swing {}", index + 1);
                if (ImGui::CollapsingHeader(title.c_str()))
                {
                    DrawAxeSwingPose("Wind up (drawn back)", settings.swings[index].windUp);
                    DrawAxeSwingPose("Strike (end of the blow)", settings.swings[index].strike);
                }
                ImGui::PopID();
            }

            // The lines of Gameplay/Weapons/Axe.h (the defaults of AxeSettings) that hold these numbers, to be pasted there.
            ImGui::Separator();
            if (ImGui::Button("Copy"))
            {
                const auto formatPose = [](const char* name, const Gameplay::AxeSwingPose& pose)
                {
                    return std::format("                .{} = {{.offset = {{{:.2f}f, {:.2f}f, {:.2f}f}},\n"
                                       "                           .rotation = {{glm::radians({:.1f}f), "
                                       "glm::radians({:.1f}f), glm::radians({:.1f}f)}}}},\n",
                                       name, pose.offset.x, pose.offset.y, pose.offset.z, glm::degrees(pose.rotation.x),
                                       glm::degrees(pose.rotation.y), glm::degrees(pose.rotation.z));
                };
                std::string text = std::format(
                    "        float reach = {:.2f}f;\n"
                    "        float arcHalfAngle = glm::radians({:.1f}f);\n"
                    "        float verticalHalfAngle = glm::radians({:.1f}f);\n"
                    "        float damage = {:.1f}f;\n"
                    "        float windUpDuration = {:.2f}f;\n"
                    "        float strikeDuration = {:.2f}f;\n"
                    "        float holdDuration = {:.2f}f;\n"
                    "        float recoverDuration = {:.2f}f;\n"
                    "        std::array<AxeSwingKeyframes, 2> swings{{{{\n",
                    settings.reach, glm::degrees(settings.arcHalfAngle), glm::degrees(settings.verticalHalfAngle),
                    settings.damage, settings.windUpDuration, settings.strikeDuration,
                    settings.holdDuration, settings.recoverDuration);
                for (const Gameplay::AxeSwingKeyframes& swing : settings.swings)
                    text += "            {\n" + formatPose("windUp", swing.windUp) + formatPose("strike", swing.strike) +
                            "            },\n";
                text += "        }};\n";
                ImGui::SetClipboardText(text.c_str());
            }
            ImGui::SetItemTooltip("Copies the blow, the timing and the poses of both swings as lines of code.");
            ImGui::SameLine();
            if (ImGui::Button("Reset"))
                settings = Gameplay::AxeSettings{};
        }

        void DrawInHandsTab(Gameplay::WeaponViewModel& weaponViewModel)
        {
            // Every weapon is held its own way: the sliders change the one in the hands (its slot; the view model takes it
            // from there every frame, see Gameplay::ShowWeaponSlot).
            Gameplay::WeaponInHands& held = weaponViewModel.slots[static_cast<std::size_t>(weaponViewModel.slot)];
            const char* heldName = Gameplay::WeaponSlotNames[static_cast<std::size_t>(weaponViewModel.slot)].data();
            ImGui::SeparatorText(std::format("Position from the eyes: {}", heldName).c_str());
            // Not called "Right": ImGui makes the ID of an item from its label, and a radio button above is "Right" already.
            DrawCentimeterSlider("Sideways", held.offset.x, 0.0f, 50.0f,
                                 "How far to the side the middle of the weapon is. For the left side it goes to the left,\n"
                                 "in the center it is ignored.");
            DrawCentimeterSlider("Up", held.offset.y, -50.0f, 10.0f, "Negative: below the eyes.");
            DrawCentimeterSlider("Forward", held.offset.z, -100.0f, 0.0f,
                                 "Negative: in front of the eyes. The middle of the shotgun: it is 1.1 m long, so at -35 cm\n"
                                 "its muzzle is about 90 cm in front of the eyes and its stock behind them.");

            ImGui::SeparatorText(std::format("Turn: {}", heldName).c_str());
            DrawDegreeSlider("Pitch", held.rotation.x, -180.0f, 180.0f, "%.1f deg",
                             "Around the axis to the right of the eyes: positive raises the front of the model.");
            DrawDegreeSlider("Yaw", held.rotation.y, -180.0f, 180.0f, "%.1f deg",
                             "Around the axis up: positive turns the front of the model to the left.");
            DrawDegreeSlider("Roll", held.rotation.z, -180.0f, 180.0f, "%.1f deg",
                             "Around the length of the model, turned first: positive turns its right side up.");

            ImGui::SeparatorText(std::format("Lens: {}", heldName).c_str());
            DrawDegreeSlider("Vertical FOV", held.verticalFOV, 20.0f, 90.0f, "%.0f deg",
                             "The field of view the weapon in the hands alone is drawn with (each weapon has its own).\n"
                             "Smaller: the weapon looks bigger and flatter; larger: smaller and more stretched in depth.\n"
                             "The world is not affected.");

            // The lines of Gameplay/GameplayState.cpp that hold these numbers, to be pasted there.
            if (ImGui::Button("Copy"))
            {
                const std::string name(heldName);
                ImGui::SetClipboardText(
                    std::format("constexpr glm::vec3 {0}Offset{{{1:.3f}f, {2:.3f}f, {3:.3f}f}};\n"
                                "constexpr glm::vec3 {0}Rotation{{glm::radians({4:.1f}f), glm::radians({5:.1f}f), "
                                "glm::radians({6:.1f}f)}};\n"
                                "constexpr float {0}VerticalFOV = glm::radians({7:.1f}f);\n",
                                name, held.offset.x, held.offset.y, held.offset.z, glm::degrees(held.rotation.x),
                                glm::degrees(held.rotation.y), glm::degrees(held.rotation.z),
                                glm::degrees(held.verticalFOV))
                        .c_str());
            }
            ImGui::SetItemTooltip("Copies the position, the turn and the FOV of the weapon in the hands as lines of code.");

            // Found from the model (the middle of the end of its barrel); fine-tuned here if the flash is off.
            ImGui::SeparatorText("Muzzle (in the model)");
            ImGui::PushID("Muzzle");
            constexpr const char* MuzzleTooltip = "Where the flash and the smoke appear.";
            DrawCentimeterSlider("Sideways", weaponViewModel.muzzle.x, -20.0f, 20.0f, MuzzleTooltip);
            DrawCentimeterSlider("Up", weaponViewModel.muzzle.y, -20.0f, 20.0f, MuzzleTooltip);
            DrawCentimeterSlider("Forward", weaponViewModel.muzzle.z, -80.0f, 0.0f, MuzzleTooltip);
            ImGui::PopID();

            Gameplay::WeaponViewModelMotionSettings& motion = weaponViewModel.motionSettings;
            ImGui::SeparatorText("Idle (standing)");
            DrawCentimeterSlider("Idle amount", motion.idleAmount, 0.0f, 2.0f,
                                 "How far the weapon rises and falls with the breath while the player stands.\n"
                                 "0 turns it off.");
            DrawSlider("Breath duration", motion.idleBreathDuration, 1.0f, 10.0f, "%.1f s",
                       "How long one breath takes. Shorter: faster, as if out of breath.");

            ImGui::SeparatorText("Bob (walking)");
            DrawCentimeterSlider("Bob amount", motion.bobAmount, 0.0f, 5.0f,
                                 "How far the weapon swings to the sides at full speed. 0 turns the bob off.");
            DrawSlider("Stride length", motion.bobStrideLength, 0.5f, 5.0f, "%.2f m",
                       "How far the player walks during one whole swing (two steps). Shorter: faster swings.");

            ImGui::SeparatorText("Sway (turning)");
            DrawCentimeterSlider("Sway amount", motion.swayAmount, 0.0f, 10.0f,
                                 "How far the weapon lags per radian (57 degrees) the view turns. 0 turns the sway off.");
            DrawCentimeterSlider("Sway maximum", motion.swayMaximum, 0.0f, 10.0f, "The farthest the weapon ever lags.");
            DrawSlider("Sway return", motion.swayReturnRate, 1.0f, 30.0f, "%.1f /s",
                       "How fast the weapon catches up with the view. Bigger: quicker, stiffer.");

            ImGui::SeparatorText("Inertia (jumping, landing)");
            DrawSlider("Jump kick", motion.jumpKick, 0.0f, 1.0f, "%.2f m/s",
                       "How hard a jump pushes the weapon down. 0 turns it off.");
            DrawSlider("Landing kick", motion.landingKickPerFallSpeed, 0.0f, 0.1f, "%.3f",
                       "How hard a landing pushes the weapon down, per m/s of the fall (a jump lands at 8.4 m/s).");
            DrawSlider("Spring stiffness", motion.springStiffness, 20.0f, 500.0f, "%.0f",
                       "How fast the weapon comes back after a kick. Bigger: quicker and smaller dips.");

            // The hands holding the weapon, posed in Blender (see Gameplay::WeaponHands).
            ImGui::SeparatorText("Hands");
            ImGui::Checkbox("Show hands", &weaponViewModel.hands.isVisible);
            ImGui::SetItemTooltip("The hands are posed in Blender: Tools/Blender/HandsPoseScene.py and ExportHandsPoses.py.");

            ImGui::Separator();
            if (ImGui::Button("Reset"))
            {
                // Only the settings of this tab go back to the defaults (the position, the turn and the FOV: of the weapon in
                // the hands); the model, the shader, the muzzle found in the model, the recoil (Recoil tab) and the current
                // motion stay.
                const Gameplay::WeaponViewModel defaults;
                held = weaponViewModel.slotDefaults[static_cast<std::size_t>(weaponViewModel.slot)];

                const Gameplay::WeaponViewModelMotionSettings recoil = motion;
                motion = defaults.motionSettings;
                motion.recoilKickBack = recoil.recoilKickBack;
                motion.recoilKickUp = recoil.recoilKickUp;
                motion.recoilStiffness = recoil.recoilStiffness;
            }
        }
    }

    void DrawWeaponTabs(Gameplay::Weapon& weapon, Gameplay::Axe& axe, Gameplay::ViewRecoil& viewRecoil,
                        Gameplay::WeaponViewModel& weaponViewModel)
    {
        // BeginTabItem() returns true for the selected tab, whose contents follow (the tab bar is the caller's).
        if (ImGui::BeginTabItem("Shot"))
        {
            DrawShotTab(weapon);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Crosshair"))
        {
            DrawCrosshairTab(weapon.crosshair);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Recoil"))
        {
            DrawRecoilTab(viewRecoil, weaponViewModel.motionSettings);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Axe"))
        {
            DrawAxeTab(axe);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("In hands"))
        {
            DrawInHandsTab(weaponViewModel);
            ImGui::EndTabItem();
        }
    }
}
