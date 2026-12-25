#include "UI/Windows/WorldWindow.h"

#include "Gameplay/Effects/Effects.h"
#include "Gameplay/Effects/Crows.h"
#include "Gameplay/Effects/FogWisps.h"
#include "Gameplay/Effects/WindLitter.h"
#include "Gameplay/Weapons/Shells.h"
#include "Physics/CharacterMovement.h"
#include "World/CollisionDebug.h"
#include "UI/UIScale.h"
#include "UI/Widgets.h"

#include <imgui.h>

namespace Abomination::UI
{
    namespace
    {
        // The window opens for the first time next to the Player window.
        constexpr ImVec2 InitialPosition(560.0f, 40.0f);

        // The four sliders every kind of impact particle has. PushID keeps the equal labels of the kinds apart for ImGui.
        void DrawParticleSettings(const char* title, int& count, float& speed, float& lifetime, float& halfSize,
                                  float maximumSpeed)
        {
            ImGui::SeparatorText(title);
            ImGui::PushID(title);
            DrawIntSlider("Count", count, 0, 30);
            DrawSlider("Speed", speed, 0.0f, maximumSpeed, "%.2f m/s");
            DrawSlider("Lifetime", lifetime, 0.05f, 3.0f, "%.2f s");
            DrawSlider("Half size", halfSize, 0.005f, 0.5f, "%.3f m");
            ImGui::PopID();
        }

        void DrawEffectsTab(Gameplay::Effects& effects)
        {
            Gameplay::EffectSettings& settings = effects.settings;
            ImGui::Text("Particles: %zu / %zu", effects.particles.GetCount(), Gameplay::ParticleSystem::MaximumParticleCount);
            ImGui::Text("Marks on walls: %zu", effects.decals.size());

            DrawParticleSettings("Sparks (wall)", settings.sparkCount, settings.sparkSpeed, settings.sparkLifetime,
                                 settings.sparkHalfSize, 15.0f);
            DrawParticleSettings("Dust (wall)", settings.dustCount, settings.dustSpeed, settings.dustLifetime,
                                 settings.dustHalfSize, 5.0f);

            Gameplay::BloodSettings& blood = effects.blood.settings;
            ImGui::SeparatorText("Blood");
            ImGui::Text("Drops: %zu, stains: %zu", effects.blood.drops.size(), effects.blood.stains.size());
            DrawIntSlider("Drops of a pellet", blood.dropCount, 0, 40);
            DrawSlider("Drop speed", blood.speed, 0.5f, 15.0f, "%.1f m/s", "Of the fastest drops.");
            DrawSlider("Drop size", blood.size, 0.2f, 4.0f, "%.2f", "Of the drops and their stains; 1: as made.");
            DrawSlider("Stain chance", blood.stainChance, 0.0f, 1.0f, "%.2f", "The part of the drops that leave a stain.");
            DrawIntSlider("Most stains", blood.maximumStainCount, 0, 2000, "Beyond this many the oldest disappear.");
            DrawSlider("Flesh distance", blood.fleshDistance, 0.0f, 10.0f, "%.1f m",
                       "Closer than this, a shot tears out scraps of flesh too.");

            ImGui::SeparatorText("Muzzle");
            DrawSlider("Flash duration", settings.flashDuration, 0.0f, 0.3f, "%.3f s");
            DrawSlider("Flash half size", settings.flashHalfSize, 0.01f, 0.4f, "%.3f m",
                       "In the space of the eyes, where the weapon in the hands is: the shotgun is 1.1 m long.");
            DrawSlider("Flash glow", settings.flashGlow, 0.5f, 4.0f, "%.2f",
                       "How much brighter than its texture the flash is.");
            DrawIntSlider("Smoke count", settings.smokeCount, 0, 20);
            DrawSlider("Smoke lifetime", settings.smokeLifetime, 0.1f, 5.0f, "%.2f s");
            DrawSlider("Smoke half size", settings.smokeHalfSize, 0.01f, 1.0f, "%.3f m");
            DrawSlider("Flash light", settings.flashLightIntensity, 0.0f, 200.0f, "%.1f",
                       "The light of a shot at 1 m; 3 lights a white surface fully, like the sun.");
            DrawSlider("Flash light range", settings.flashLightRange, 0.5f, 30.0f, "%.1f m");
            DrawSlider("Flash light duration", settings.flashLightDuration, 0.01f, 0.5f, "%.3f s",
                       "How long the light of a shot takes to fade out.");
            ImGui::ColorEdit3("Flash light color", &settings.flashLightColor.x);

            ImGui::SeparatorText("Marks on walls");
            DrawSlider("Mark half size", settings.markHalfSize, 0.005f, 0.2f, "%.3f m");
            DrawIntSlider("Most marks", settings.maximumMarkCount, 0, 512, "Beyond this many the oldest marks disappear.");

            if (ImGui::Button("Reset"))
            {
                settings = Gameplay::EffectSettings{};
                blood = Gameplay::BloodSettings{};
            }
            ImGui::SameLine();
            if (ImGui::Button("Clear"))
                Gameplay::ClearEffects(effects);
        }

        void DrawWindTab(Gameplay::FogWispSettings& wisps, Gameplay::WindLitterSettings& litter, Gameplay::Crows& flock)
        {
            ImGui::SeparatorText("Wisps of fog");
            DrawIntSlider("Count", wisps.count, 0, 150, "How many there are around the eyes.");
            DrawSlider("Radius", wisps.radius, 5.0f, 80.0f, "%.0f m");
            DrawSlider("Opacity", wisps.opacity, 0.0f, 1.0f, "%.2f", "How much a wisp hides, seen through its middle.");
            DrawSlider("Brightness", wisps.brightness, 0.5f, 4.0f, "%.2f", "1: as bright as the fog of the map.");
            DrawSlider("Smallest reach", wisps.smallestReach.x, 0.3f, 10.0f, "%.1f m");
            DrawSlider("Smallest height", wisps.smallestReach.y, 0.1f, 5.0f, "%.2f m");
            DrawSlider("Largest reach", wisps.largestReach.x, 0.3f, 10.0f, "%.1f m");
            DrawSlider("Largest height", wisps.largestReach.y, 0.1f, 5.0f, "%.2f m");
            DrawSlider("Speed", wisps.speed, 0.0f, 5.0f, "%.2f m/s", "In the strongest gust; half of it in a lull.");
            DrawSlider("Fade time", wisps.fadeTime, 0.5f, 10.0f, "%.1f s");

            // The names after ## tell the sliders of the leaves from those of the fog; they are not shown.
            ImGui::SeparatorText("Leaves and twigs");
            DrawIntSlider("Count##Litter", litter.count, 0, 1000, "How many lie and fly around the eyes.");
            DrawSlider("Radius##Litter", litter.radius, 5.0f, 60.0f, "%.0f m");
            DrawSlider("Smallest half size", litter.smallestHalfSize, 0.01f, 0.3f, "%.3f m");
            DrawSlider("Largest half size", litter.largestHalfSize, 0.01f, 0.3f, "%.3f m");
            DrawSlider("Brightness##Litter", litter.brightness, 0.2f, 4.0f, "%.2f");
            DrawSlider("Lift rate", litter.liftRate, 0.0f, 2.0f, "%.2f 1/s",
                       "The part of the lying pieces the strongest gust lifts every second.");
            DrawSlider("Wind speed", litter.windSpeed, 0.0f, 10.0f, "%.1f m/s");
            DrawSlider("Sink speed", litter.sinkSpeed, 0.1f, 4.0f, "%.2f m/s");
            DrawSlider("Falling leaves", litter.fallRate, 0.0f, 10.0f, "%.1f 1/s", "From the trees around the eyes.");

            ImGui::SeparatorText("Crows");
            Gameplay::CrowSettings& crows = flock.settings;
            ImGui::TextUnformatted("The flock over the highest building");
            DrawIntSlider("Count##Crows", crows.count, 0, 40);
            DrawSlider("Lowest height", crows.lowestHeight, -30.0f, 30.0f, "%.0f m", "Over the top of the building.");
            DrawSlider("Highest height", crows.highestHeight, -30.0f, 30.0f, "%.0f m");
            DrawSlider("Smallest circle", crows.smallestCircle, 3.0f, 60.0f, "%.0f m");
            DrawSlider("Largest circle", crows.largestCircle, 3.0f, 60.0f, "%.0f m");
            DrawSlider("Speed##Crows", crows.speed, 0.0f, 20.0f, "%.1f m/s");
            ImGui::TextUnformatted("The ones that pass");
            DrawSlider("Shortest pause", crows.shortestPause, 0.5f, 60.0f, "%.1f s");
            DrawSlider("Longest pause", crows.longestPause, 0.5f, 120.0f, "%.1f s");
            DrawIntSlider("Largest group", crows.largestGroup, 0, 8, "0: none pass.");
            DrawSlider("Passing distance", crows.passingDistance, 30.0f, 200.0f, "%.0f m", "Where their way begins and ends.");
            DrawSlider("Passing lowest height", crows.passingLowestHeight, 5.0f, 50.0f, "%.0f m", "Over the eyes.");
            DrawSlider("Passing highest height", crows.passingHighestHeight, 5.0f, 50.0f, "%.0f m");
            DrawSlider("Passing speed", crows.passingSpeed, 2.0f, 25.0f, "%.1f m/s");
            ImGui::TextUnformatted("All of them");
            DrawSlider("Strokes", crows.strokeRate, 0.5f, 8.0f, "%.1f 1/s", "Strokes of the wings per second.");
            DrawSlider("Size##Crows", crows.size, 0.5f, 5.0f, "%.2f", "1: half a meter from beak to tail, a real crow.");
            // The circles and heights are chosen when a crow comes.
            if (ImGui::Button("Fly in again"))
                Gameplay::ClearCrows(flock);
            if (ImGui::Button("Reset"))
            {
                wisps = Gameplay::FogWispSettings{};
                litter = Gameplay::WindLitterSettings{};
                crows = Gameplay::CrowSettings{};
            }
        }

        void DrawPhysicsTab(Physics::PhysicsSettings& physicsSettings, World::CollisionDebugSettings& collisionSettings)
        {
            DrawSlider("Gravity", physicsSettings.gravity, 0.0f, 50.0f, "%.1f m/s²",
                       "Pulls everything down. Quake: 25 m/s² (800 units/s²); the real world: 9.81.");
            ImGui::Checkbox("Draw collider bounds", &collisionSettings.areColliderBoundsVisible);
            ImGui::SetItemTooltip("The bounding box of every collider (orange): the quick test before its planes.");
            ImGui::Checkbox("Free camera collides", &collisionSettings.doesCameraCollide);
            ImGui::SetItemTooltip("The free-fly camera (F2) slides along walls instead of flying through them.");

            ImGui::Separator();
            if (ImGui::Button("Reset"))
                physicsSettings = Physics::PhysicsSettings{};
        }

        void DrawShellsTab(Gameplay::Shells& shells, entt::registry& registry)
        {
            Gameplay::ShellSettings& settings = shells.settings;
            ImGui::Text("Shells in the level: %zu", shells.shells.size());

            ImGui::SeparatorText("Throw");
            DrawSlider("To the side", settings.sideSpeed, 0.0f, 6.0f, "%.2f m/s",
                       "How fast the shell flies out to the right side of the weapon.");
            DrawSlider("Up", settings.upSpeed, -2.0f, 4.0f, "%.2f m/s", "How fast it flies up (of the weapon).");
            DrawSlider("Back", settings.backSpeed, -2.0f, 3.0f, "%.2f m/s", "How fast it flies back, towards the stock.");
            DrawSlider("Speed variation", settings.speedVariation, 0.0f, 0.6f, "%.2f",
                       "How much every throw changes the speed (0.2: by up to 20%).");
            DrawDegreeSlider("Spin", settings.spinSpeed, 0.0f, 3000.0f, "%.0f deg/s", "How fast it turns end over end.");
            DrawCentimeterSlider("Window right", settings.windowOffset.x, -5.0f, 5.0f,
                                 "Moves the place it comes out of along the weapon's right.");
            DrawCentimeterSlider("Window up", settings.windowOffset.y, -5.0f, 5.0f,
                                 "Moves the place it comes out of along the weapon's up.");
            DrawCentimeterSlider("Window back", settings.windowOffset.z, -20.0f, 20.0f,
                                 "Moves the place it comes out of along the barrel, towards the stock.");

            ImGui::SeparatorText("Bounces");
            DrawSlider("Bounce", settings.bounce, 0.0f, 1.0f, "%.2f",
                       "The part of the speed into a surface it jumps back with.");
            DrawSlider("Slide", settings.slide, 0.0f, 1.0f, "%.2f",
                       "The part of the speed along a surface it keeps after a bounce.");
            DrawSlider("Rest speed", settings.restSpeed, 0.05f, 2.0f, "%.2f m/s", "Slower than this on a floor it lies down.");
            DrawIntSlider("Maximum count", settings.maximumCount, 1, 100,
                          "How many shells lie in the level; a new one replaces the oldest.");
            DrawSlider("Sound from", settings.soundSpeed, 0.0f, 3.0f, "%.2f m/s",
                       "A bounce is heard when the shell hits a surface faster than this.");
            DrawSlider("Full volume at", settings.fullVolumeSpeed, 0.5f, 8.0f, "%.2f m/s");
            DrawSlider("Sound fade-out", settings.soundFadeOut, 0.0f, 1.0f, "%.2f s",
                       "How long the ringing of the last bounce fades out once the shell lies still.");

            ImGui::SeparatorText("Smoke");
            DrawIntSlider("Window puffs", settings.windowSmokeCount, 0, 10, "Puffs of smoke out of the window.");
            DrawSlider("Window lifetime", settings.windowSmokeLifetime, 0.1f, 2.0f, "%.2f s");
            DrawCentimeterSlider("Window size", settings.windowSmokeHalfSize, 0.5f, 20.0f, "Half the size of a puff.");
            DrawSlider("Trail duration", settings.trailDuration, 0.0f, 2.0f, "%.2f s",
                       "How long the shell trails smoke after the throw.");
            DrawSlider("Trail interval", settings.trailInterval, 0.005f, 0.2f, "%.3f s",
                       "Time between two puffs of the trail.");
            DrawSlider("Trail lifetime", settings.trailLifetime, 0.1f, 2.0f, "%.2f s");
            DrawCentimeterSlider("Trail size", settings.trailHalfSize, 0.2f, 10.0f, "Half the size of a puff of the trail.");

            ImGui::Separator();
            if (ImGui::Button("Reset"))
                settings = Gameplay::ShellSettings{};
            ImGui::SameLine();
            if (ImGui::Button("Remove shells"))
                Gameplay::ClearShells(shells, registry);
        }
    }

    void DrawWorldWindow(bool* isOpen, Physics::PhysicsSettings& physicsSettings,
                         World::CollisionDebugSettings& collisionSettings, Gameplay::Effects& effects, Gameplay::Shells& shells,
                         Gameplay::FogWispSettings& fogWisps, Gameplay::WindLitterSettings& litter,
                         Gameplay::Crows& crows,
                         entt::registry& registry, bool& isSaveRequested)
    {
        ImGui::SetNextWindowPos(ScaleToUI(InitialPosition), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("World", isOpen))
        {
            ImGui::End();
            return;
        }

        if (ImGui::BeginTabBar("WorldTabs"))
        {
            if (ImGui::BeginTabItem("Physics"))
            {
                DrawPhysicsTab(physicsSettings, collisionSettings);
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Effects"))
            {
                DrawEffectsTab(effects);
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Wind"))
            {
                DrawWindTab(fogWisps, litter, crows);
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Shells"))
            {
                DrawShellsTab(shells, registry);
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        DrawSaveButton("Save world", isSaveRequested,
                       "Writes the gravity, the effects and the shells (Assets/Settings/World.settings), so the game\n"
                       "starts with them. Not the debug switches.");

        ImGui::End();
    }
}
