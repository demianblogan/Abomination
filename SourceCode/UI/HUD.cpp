#include "UI/HUD.h"

#include "Core/Logging/Log.h"
#include "Core/Math/Spring.h"
#include "Gameplay/Camera/MouseLook.h"
#include "Gameplay/Characters/Armor.h"
#include "Gameplay/Characters/Health.h"
#include "Gameplay/GameplayState.h"
#include "Gameplay/Pickups/PickupKinds.h"
#include "Gameplay/Player/DamageReaction.h"
#include "Gameplay/Player/PlayerDeath.h"
#include "Gameplay/Weapons/Ammo.h"
#include "Gameplay/Weapons/Axe.h"
#include "Gameplay/Weapons/Crosshair.h"
#include "UI/GameplayOptionRows.h"
#include "Gameplay/Weapons/Weapon.h"
#include "Gameplay/Weapons/WeaponSwitch.h"
#include "Gameplay/Weapons/WeaponWheel.h"
#include "Renderer/Camera/CameraLens.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/ElementDocument.h>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/ext/vector_int3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <numbers>
#include <string>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // The window height the sizes in dp are written for (see GameUI).
        constexpr float ReferenceHeight = 1080.0f;

        // The red vignette of a blow: its strength for a blow of VignetteFullDamage or more, never weaker than
        // VignetteMinimum, and how fast it fades (strength per second). The green one of healing is full
        // for a heal of HealVignetteFullAmount or more and hardly seen for a small one (from HealVignetteMinimum up).
        constexpr float VignetteFullDamage = 12.0f;
        constexpr float VignetteMinimum = 0.5f;
        constexpr float VignetteFadeRate = 1.2f;
        constexpr float HealVignetteFullAmount = 100.0f;
        constexpr float HealVignetteMinimum = 0.1f;
        constexpr float HealVignetteFadeRate = 2.0f;

        // The shake of the health and armor after a blow: how far (dp), how fast (back and forth per second) and how
        // long (seconds); it dies down evenly.
        constexpr float ShakeDistance = 8.0f;
        constexpr float ShakeFrequency = 18.0f;
        constexpr float ShakeDuration = 0.35f;

        // The blinking of the ammunition after an empty click: two blinks, each BlinkPeriod long, half of it nearly
        // invisible.
        constexpr float BlinkPeriod = 0.2f;
        constexpr int BlinkCount = 2;
        constexpr float BlinkOpacity = 0.15f;

        // At this many or less the ammunition is red (as in HUD.rml).
        constexpr int LowAmmo = 10;

        // How far the ammunition sinks while it hides with a weapon that has none (the axe), in dp at its bottom.
        constexpr float AmmoHideDrop = 40.0f;

        // The pulse of the health with a beat of the heart: how much bigger its icon and number get at the beat, and how fast
        // it shrinks back (pulse per second).
        constexpr float HeartPulseScale = 0.22f;
        constexpr float HeartPulseFadeRate = 6.0f;

        // The flash of a number when something picked up adds to it: white-green at once, then green for GainHoldDuration,
        // then back to its own color until GainDuration is over (seconds). It jumps to this much bigger and shrinks back in
        // GainJumpDuration.
        constexpr glm::vec3 GainFlashColor{0.86f, 1.0f, 0.78f};
        constexpr glm::vec3 GainColor{0.36f, 0.86f, 0.28f};
        constexpr float GainFlashDuration = 0.12f;
        constexpr float GainHoldDuration = 0.7f;
        constexpr float GainDuration = 1.2f;
        constexpr float GainJumpScale = 0.3f;
        constexpr float GainJumpDuration = 0.3f;

        // The colors of the numbers without a flash, and when little is left (as in HUD.rcss).
        constexpr glm::vec3 NumberColor{0.941f, 0.902f, 0.824f};
        constexpr glm::vec3 LowNumberColor{0.910f, 0.220f, 0.165f};

        // Shells picked up with the axe in the hands: the hidden ammunition comes up for this long (seconds), moving for
        // AmmoPeekMoveDuration at both ends.
        constexpr float AmmoPeekDuration = 2.0f;
        constexpr float AmmoPeekMoveDuration = 0.2f;

        // How far to the right the hint of something found begins and ends, how far from the top of the screen it is, and how
        // much lower the second of two (dp; the height is that of HUD.rcss and a gap).
        constexpr float HintSlide = 40.0f;
        constexpr float HintTop = 40.0f;
        constexpr float HintStep = 156.0f;

        // The arcs of the damage direction: at this part of the window height from the middle, gone after
        // DamageArcDuration seconds (fading out all the time).
        constexpr float DamageArcRadius = 0.25f;
        constexpr float DamageArcDuration = 1.0f;

        // The angles of the four lines of a hit marker on the screen: up-right, up-left, down-left, down-right (+Y is
        // down on the screen, so up-right is -45 degrees).
        constexpr std::array<float, 4> MarkerAngles = {-45.0f, -135.0f, 135.0f, 45.0f};
    }

    std::unique_ptr<HUD> HUD::Load(Rml::Context& context, const std::string& documentPath)
    {
        auto hudPointer = std::make_unique<HUD>();
        HUD& hud = *hudPointer;

        // The data model must exist before the document that uses it is loaded. Bind gives RmlUi the address of every
        // value: the HUD lives on the heap, so the addresses stay valid.
        Rml::DataModelConstructor constructor = context.CreateDataModel("hud");
        if (constructor)
        {
            constructor.Bind("health", &hud.m_health);
            constructor.Bind("armor", &hud.m_armor);
            constructor.Bind("ammo", &hud.m_ammo);
            constructor.Bind("lowHealth", &hud.m_lowHealth);
            constructor.Bind("ammoIcon", &hud.m_ammoIcon);
            hud.m_model = constructor.GetModelHandle();
        }

        hud.m_document = context.LoadDocument(documentPath);
        if (hud.m_document == nullptr)
        {
            Core::Log::Write(Core::LogCategory::UI, Core::LogLevel::Warning, "HUD not loaded: {}", documentPath);
            return hudPointer;
        }

        Rml::ElementDocument& document = *hud.m_document;
        hud.m_damageVignette = document.GetElementById("vignette-damage");
        hud.m_healVignette = document.GetElementById("vignette-heal");
        hud.m_leftCounters = document.GetElementById("counters-left");
        hud.m_rightCounters = document.GetElementById("counters-right");
        hud.m_flashlightIcon = document.GetElementById("flashlight-icon");
        hud.m_healthCounter.element = document.GetElementById("health-counter");
        hud.m_armorCounter.element = document.GetElementById("armor-counter");
        hud.m_ammoCounter.element = document.GetElementById("ammo-counter");
        hud.m_crosshairCircle = document.GetElementById("crosshair-circle");
        hud.m_crosshairDot = document.GetElementById("crosshair-dot");
        for (std::size_t index = 0; index < hud.m_markers.size(); ++index)
            hud.m_markers[index] = document.GetElementById(std::format("marker-{}", index));
        for (std::size_t index = 0; index < hud.m_damageArcs.size(); ++index)
            hud.m_damageArcs[index].element = document.GetElementById(std::format("damage-arc-{}", index));
        hud.m_crosshair = document.GetElementById("crosshair");
        for (std::size_t index = 0; index < hud.m_corners.size(); ++index)
        {
            Corner& corner = hud.m_corners[index];
            corner.element = document.GetElementById(std::format("corner-{}", index));
            for (std::size_t arm = 0; arm < 2; ++arm)
            {
                corner.outlines[arm] = document.GetElementById(std::format("corner-{}-outline-{}", index, arm));
                corner.bars[arm] = document.GetElementById(std::format("corner-{}-bar-{}", index, arm));
            }
        }
        for (std::size_t index = 0; index < hud.m_pelletDots.size(); ++index)
            hud.m_pelletDots[index].element = document.GetElementById(std::format("pellet-{}", index));
        hud.m_letterHint = FindHint(document, "letter-hint");
        hud.m_flashlightHint = FindHint(document, "flashlight-hint");
        hud.m_wheel = document.GetElementById("wheel");
        for (std::size_t index = 0; index < hud.m_wheelIcons.size(); ++index)
        {
            hud.m_wheelIcons[index] = document.GetElementById(std::format("wheel-icon-{}", index));
            hud.m_wheelNumbers[index] = document.GetElementById(std::format("wheel-number-{}", index));
        }
        hud.m_wheelAmmo = document.GetElementById("wheel-ammo");
        hud.m_wheelAmmoIcon = document.GetElementById("wheel-ammo-icon");
        hud.m_wheelAmmoNumber = document.GetElementById("wheel-ammo-number");

        return hudPointer;
    }

    void HUD::Hide()
    {
        if (m_document != nullptr)
            SetShown(*m_document, false);

        // Back in the level, the counts are taken as they are then, without reacting to them.
        m_hasSeenCounts = false;
    }

    void HUD::Update(const Gameplay::GameplayState& gameplay, const entt::registry& registry, glm::vec2 viewportSize,
                     float deltaTime)
    {
        if (m_document == nullptr)
            return;

        // Only the living player has a HUD: the free-fly camera shows the world without it, and at death it fades out
        // (see PlayerDeath).
        const float opacity = Gameplay::CalculateHUDOpacity(gameplay.playerDeath);
        const bool isVisible = gameplay.controlMode == Gameplay::ControlMode::Player && opacity > 0.0f;
        SetShown(*m_document, isVisible);
        SetOpacity(m_document, opacity);

        // The counts are followed even while the HUD is hidden, so a blow taken in the free-fly camera does not flash
        // when the HUD comes back.
        UpdateValues(gameplay, registry);
        if (!isVisible)
        {
            m_hasSeenCounts = false;
            return;
        }

        // What the options switched off: the counters, the crosshair (the arcs of a blow stay).
        SetVisible(m_leftCounters, m_gameplayOptions.isHUDShown);
        SetVisible(m_rightCounters, m_gameplayOptions.isHUDShown);
        SetVisible(m_flashlightIcon, m_gameplayOptions.isHUDShown && gameplay.flashlight.isOn);
        SetProperty(m_crosshair, "display", m_gameplayOptions.isCrosshairShown ? "block" : "none");

        UpdateReactions(gameplay, registry, viewportSize, deltaTime);
        UpdateWeaponWheel(gameplay, registry, viewportSize);
        UpdateHints(gameplay);

        // With the shotgun the circle is exactly as wide as the spread on the screen (it shows where the pellets land),
        // widened by the pulse of a shot. With the axe it is a small ring, shown only while something is within reach.
        // The other sizes are in dp and follow the height of the window.
        const auto& weapon = registry.get<Gameplay::Weapon>(gameplay.player);
        const float pixelsPerDp = viewportSize.y / ReferenceHeight;
        const auto* weaponSwitch = registry.try_get<Gameplay::WeaponSwitch>(gameplay.player);
        const auto* axe = registry.try_get<Gameplay::Axe>(gameplay.player);
        if (weaponSwitch != nullptr && weaponSwitch->held == Gameplay::WeaponSlot::Axe && axe != nullptr)
        {
            UpdateCrosshair(gameplay, registry, weapon.crosshair.axeRingRadius * pixelsPerDp, axe->hasTargetInReach, false,
                            pixelsPerDp, deltaTime);
            return;
        }
        const float verticalFOV = registry.get<Renderer::CameraLens>(gameplay.player).verticalFOV;
        const float spreadRadius =
            Gameplay::CalculateSpreadRadiusOnScreen(weapon.settings.spreadAngle, verticalFOV, viewportSize.y);
        UpdateCrosshair(gameplay, registry, spreadRadius * (1.0f + m_pulse), false, true, pixelsPerDp, deltaTime);
    }

    HUD::Hint HUD::FindHint(Rml::ElementDocument& document, const std::string& name)
    {
        return {.element = document.GetElementById(name),
                .icon = document.GetElementById(name + "-icon"),
                .press = document.GetElementById(name + "-press"),
                .key = document.GetElementById(name + "-key"),
                .pads = {document.GetElementById(name + "-xbox"), document.GetElementById(name + "-playstation")}};
    }

    void HUD::SetLetterPrompt(const ButtonPrompt& prompt)
    {
        SetPrompt(m_letterHint, prompt);
    }

    void HUD::SetFlashlightPrompt(const ButtonPrompt& prompt)
    {
        SetPrompt(m_flashlightHint, prompt);
    }

    void HUD::SetPrompt(Hint& hint, const ButtonPrompt& prompt)
    {
        // Nothing bound: only the news, without a button.
        const bool isGamepad = prompt.gamepad.has_value();
        SetProperty(hint.press, "display", isGamepad || !prompt.key.empty() ? "flex" : "none");
        SetProperty(hint.key, "display", isGamepad ? "none" : "block");
        for (std::size_t kind = 0; kind < hint.pads.size(); ++kind)
        {
            const bool isInHands = isGamepad && kind == static_cast<std::size_t>(*prompt.gamepad);
            SetProperty(hint.pads[kind], "display", isInHands ? "block" : "none");
        }
        if (hint.key != nullptr && !isGamepad && prompt.key != hint.shownKey)
        {
            hint.key->SetInnerRML(prompt.key);
            hint.shownKey = prompt.key;
        }
    }

    glm::vec2 HUD::GetLetterHintPlace() const
    {
        if (m_letterHint.icon == nullptr)
            return glm::vec2(0.0f);
        const Rml::Vector2f corner = m_letterHint.icon->GetAbsoluteOffset(Rml::BoxArea::Border);
        const Rml::Vector2f size = m_letterHint.icon->GetBox().GetSize(Rml::BoxArea::Border);
        return {corner.x + size.x * 0.5f, corner.y + size.y * 0.5f};
    }

    void HUD::UpdateHints(const Gameplay::GameplayState& gameplay)
    {
        UpdateHint(m_letterHint, m_flashlightHint, gameplay.letters.hint);
        UpdateHint(m_flashlightHint, m_letterHint, gameplay.flashlight.hint);
    }

    void HUD::UpdateHint(Hint& hint, const Hint& other, const Gameplay::FoundHint& state)
    {
        const float opacity = Gameplay::CalculateHintOpacity(state);
        const bool wasShown = std::exchange(hint.isShown, opacity > 0.0f);
        SetVisible(hint.element, hint.isShown);
        if (!hint.isShown)
            return;

        // Its place is chosen as it comes and kept until it goes, so it does not jump when the other one goes.
        if (!wasShown)
        {
            hint.place = other.isShown && other.place == 0 ? 1 : 0;
            SetProperty(hint.element, "top", std::format("{:.0f}dp", HintTop + HintStep * static_cast<float>(hint.place)));
        }
        SetOpacity(hint.element, opacity);

        // Slower and slower towards its place (the square of what is left of the way).
        const float left = (1.0f - opacity) * (1.0f - opacity);
        SetProperty(hint.element, "transform", std::format("translateX({:.1f}dp)", HintSlide * left));
    }

    void HUD::UpdateGains(const Gameplay::GameplayState& gameplay, float deltaTime)
    {
        for (Counter* counter : {&m_healthCounter, &m_armorCounter, &m_ammoCounter})
            counter->secondsSinceGain += deltaTime;

        // Several things may be taken at once; of more than the game remembers only the last are known.
        const int remembered = static_cast<int>(gameplay.lastPickups.size());
        m_seenPickupCount = std::max(m_seenPickupCount, gameplay.pickupCount - remembered);
        for (; m_seenPickupCount < gameplay.pickupCount; ++m_seenPickupCount)
        {
            const std::size_t kind = gameplay.lastPickups[static_cast<std::size_t>(m_seenPickupCount % remembered)];
            switch (Gameplay::GetPickupKinds()[kind].effect)
            {
            case Gameplay::PickupEffect::Health:
                m_healthCounter.secondsSinceGain = 0.0f;
                break;
            case Gameplay::PickupEffect::Armor:
                m_armorCounter.secondsSinceGain = 0.0f;
                break;
            case Gameplay::PickupEffect::Shells:
            case Gameplay::PickupEffect::Shotgun:
                m_ammoCounter.secondsSinceGain = 0.0f;
                break;
            case Gameplay::PickupEffect::Letter:
            case Gameplay::PickupEffect::Flashlight:
                break;
            }
        }
    }

    float HUD::UpdateCounterFlash(const Counter& counter, bool isLow)
    {
        if (counter.element == nullptr)
            return 0.0f;

        const float time = counter.secondsSinceGain;
        if (time >= GainDuration)
        {
            // The style sheet colors it again (only when a flash has just ended: removing is a change for RmlUi).
            if (counter.element->GetLocalProperty("color") != nullptr)
                counter.element->RemoveProperty("color");
            return 0.0f;
        }

        const float flash = std::max(1.0f - time / GainFlashDuration, 0.0f);
        const float fade = std::clamp((time - GainHoldDuration) / (GainDuration - GainHoldDuration), 0.0f, 1.0f);
        const glm::vec3 color =
            glm::mix(glm::mix(GainColor, GainFlashColor, flash), isLow ? LowNumberColor : NumberColor, fade);
        const glm::ivec3 bytes(color * 255.0f);
        SetProperty(counter.element, "color", std::format("rgb({}, {}, {})", bytes.r, bytes.g, bytes.b));

        // The jump: at once to its biggest, then back, slower and slower.
        const float jump = std::max(1.0f - time / GainJumpDuration, 0.0f);
        return GainJumpScale * jump * jump;
    }

    void HUD::UpdateValues(const Gameplay::GameplayState& gameplay, const entt::registry& registry)
    {
        // The numbers, rounded up so that 0.5 health left still shows 1 (0 means dead).
        const auto setValue = [this](int& value, int newValue, const char* name)
        {
            if (value == newValue)
                return;
            value = newValue;
            m_model.DirtyVariable(name);
        };

        const auto& health = registry.get<Gameplay::Health>(gameplay.player);
        const auto* armor = registry.try_get<Gameplay::Armor>(gameplay.player);
        const auto* reaction = registry.try_get<Gameplay::DamageReaction>(gameplay.player);
        setValue(m_health, static_cast<int>(std::ceil(health.current)), "health");
        setValue(m_armor, armor != nullptr ? static_cast<int>(std::ceil(armor->current)) : 0, "armor");
        setValue(m_lowHealth, reaction != nullptr ? static_cast<int>(reaction->lowHealth) : 0, "lowHealth");

        if (const auto* weapon = registry.try_get<Gameplay::Weapon>(gameplay.player); weapon != nullptr)
        {
            const auto* ammo = registry.try_get<Gameplay::Ammo>(gameplay.player);
            const Gameplay::AmmoType type = weapon->settings.ammoType;
            setValue(m_ammo, ammo != nullptr ? Gameplay::GetAmmo(*ammo, type) : 0, "ammo");

            const Rml::String icon = std::format("Icons/{}.png", Gameplay::AmmoTypeNames[static_cast<std::size_t>(type)]);
            if (icon != m_ammoIcon)
            {
                m_ammoIcon = icon;
                m_model.DirtyVariable("ammoIcon");
            }
        }
    }

    void HUD::UpdateReactions(const Gameplay::GameplayState& gameplay, const entt::registry& registry,
                              glm::vec2 viewportSize, float deltaTime)
    {
        const auto& reaction = registry.get<Gameplay::DamageReaction>(gameplay.player);
        const auto& weapon = registry.get<Gameplay::Weapon>(gameplay.player);
        if (!m_hasSeenCounts)
        {
            m_seenDamageCount = reaction.damageCount;
            m_seenHealCount = reaction.healCount;
            m_seenHeartbeatCount = reaction.heartbeatCount;
            m_seenEmptyClickCount = weapon.emptyClickCount;
            m_seenHitCount = weapon.hitCount;
            m_seenKillCount = weapon.killCount;
            m_seenShotCount = weapon.shotCount;
            m_seenPickupCount = gameplay.pickupCount;
            m_hasSeenCounts = true;
        }
        UpdateGains(gameplay, deltaTime);

        // A blow: the vignette, the shake and an arc towards where it came from.
        if (reaction.damageCount != m_seenDamageCount)
        {
            m_seenDamageCount = reaction.damageCount;
            const float strength = std::max(VignetteMinimum, std::min(1.0f, reaction.lastDamage / VignetteFullDamage));
            m_damageVignetteStrength = std::max(m_damageVignetteStrength, strength);
            m_secondsSinceShake = 0.0f;

            if (reaction.lastDamageDirection.has_value())
            {
                DamageArc& arc = m_damageArcs[m_nextDamageArc];
                arc.direction = *reaction.lastDamageDirection;
                arc.age = 0.0f;
                m_nextDamageArc = (m_nextDamageArc + 1) % m_damageArcs.size();
            }
        }

        if (reaction.healCount != m_seenHealCount)
        {
            m_seenHealCount = reaction.healCount;
            const float share = std::min(1.0f, reaction.lastHeal / HealVignetteFullAmount);
            m_healVignetteStrength =
                std::max(m_healVignetteStrength, HealVignetteMinimum + (1.0f - HealVignetteMinimum) * share);
        }

        if (reaction.heartbeatCount != m_seenHeartbeatCount)
        {
            m_seenHeartbeatCount = reaction.heartbeatCount;
            m_heartPulse = 1.0f;
        }

        if (weapon.emptyClickCount != m_seenEmptyClickCount)
        {
            m_seenEmptyClickCount = weapon.emptyClickCount;
            m_secondsSinceEmptyClick = 0.0f;
        }

        // The vignettes fade out evenly.
        m_damageVignetteStrength = std::max(0.0f, m_damageVignetteStrength - VignetteFadeRate * deltaTime);
        m_healVignetteStrength = std::max(0.0f, m_healVignetteStrength - HealVignetteFadeRate * deltaTime);
        SetOpacity(m_damageVignette, m_gameplayOptions.arePainEffectsEnabled ? m_damageVignetteStrength : 0.0f);
        SetOpacity(m_healVignette, m_healVignetteStrength);

        // The shake: back and forth sideways, dying down evenly.
        const float pixelsPerDp = viewportSize.y / ReferenceHeight;
        m_secondsSinceShake += deltaTime;
        if (m_leftCounters != nullptr)
        {
            float shake = 0.0f;
            if (m_secondsSinceShake < ShakeDuration)
            {
                const float fade = 1.0f - m_secondsSinceShake / ShakeDuration;
                shake = std::sin(m_secondsSinceShake * ShakeFrequency * 2.0f * std::numbers::pi_v<float>) * ShakeDistance *
                        pixelsPerDp * fade;
            }
            SetProperty(m_leftCounters, "transform", std::format("translateX({:.2f}px)", shake));
        }

        // The pulse of the health (its icon and number) with the heart: big at the beat, shrinking back.
        m_heartPulse = std::max(0.0f, m_heartPulse - HeartPulseFadeRate * deltaTime);
        const float healthJump = UpdateCounterFlash(m_healthCounter, m_health <= m_lowHealth);
        SetProperty(m_healthCounter.element, "transform",
                    std::format("scale({:.3f})", 1.0f + HeartPulseScale * m_heartPulse + healthJump));
        SetProperty(m_armorCounter.element, "transform",
                    std::format("scale({:.3f})", 1.0f + UpdateCounterFlash(m_armorCounter, false)));

        // The ammunition goes with the weapon that uses it: with the axe in the hands it is hidden. It sinks and fades as
        // the weapon goes down and comes back as the shotgun comes up (see WeaponSwitch::lowering), so it changes with
        // the weapon, not before it.
        float ammoShown = 1.0f;
        if (const auto* weaponSwitch = registry.try_get<Gameplay::WeaponSwitch>(gameplay.player); weaponSwitch != nullptr)
            ammoShown = weaponSwitch->held == Gameplay::WeaponSlot::Axe ? 0.0f : 1.0f - weaponSwitch->lowering;

        // Shells found with the axe in the hands: the number comes up for a moment, or nobody would see it grow.
        const float peekTime = m_ammoCounter.secondsSinceGain;
        const float peek = std::clamp(std::min(peekTime, AmmoPeekDuration - peekTime) / AmmoPeekMoveDuration, 0.0f, 1.0f);
        ammoShown = std::max(ammoShown, peek);

        // The blinking of the ammunition: nearly invisible in the first half of every blink period.
        m_secondsSinceEmptyClick += deltaTime;
        if (m_ammoCounter.element != nullptr)
        {
            const bool isBlinking = m_secondsSinceEmptyClick < BlinkPeriod * BlinkCount;
            const bool isDim = isBlinking && std::fmod(m_secondsSinceEmptyClick, BlinkPeriod) < BlinkPeriod * 0.5f;
            SetOpacity(m_ammoCounter.element, (isDim ? BlinkOpacity : 1.0f) * ammoShown);
            const float jump = UpdateCounterFlash(m_ammoCounter, m_ammo <= LowAmmo);
            SetProperty(m_ammoCounter.element, "transform",
                        std::format("translateY({:.1f}dp) scale({:.3f})", (1.0f - ammoShown) * AmmoHideDrop, 1.0f + jump));
        }

        UpdateDamageArcs(registry.get<Gameplay::LookAngles>(gameplay.player).yaw, viewportSize.y * DamageArcRadius,
                         deltaTime);
    }

    void HUD::UpdateWeaponWheel(const Gameplay::GameplayState& gameplay, const entt::registry& registry,
                                glm::vec2 viewportSize)
    {
        const auto* wheel = registry.try_get<Gameplay::WeaponWheel>(gameplay.player);
        const float openness = wheel != nullptr ? wheel->openness : 0.0f;
        SetOpacity(m_crosshair, 1.0f - openness);
        SetVisible(m_wheel, openness > 0.0f);
        if (openness <= 0.0f)
            return;
        SetOpacity(m_wheel, openness);

        // Placed as the ring is (see WeaponWheel.frag): it grows from 85% as it opens; the chosen segment slides out by
        // 7 pixels of the art and its icon grows a little, briefly more when the wheel closes with it taken.
        const Gameplay::WeaponWheelLayout layout = Gameplay::CalculateWeaponWheelLayout(viewportSize);
        const float scale = 0.85f + 0.15f * openness;
        const float pixel = layout.pixelSize * scale;
        const float middleRadius = (layout.outerRadius + layout.innerRadius) * 0.5f * scale;
        const bool isTaken = !wheel->isOpen && wheel->secondsSinceTaken < wheel->settings.closeDuration;
        const auto place = [](Rml::Element* element, glm::vec2 center, float size)
        {
            SetProperty(element, "left", std::format("{:.1f}px", center.x - size * 0.5f));
            SetProperty(element, "top", std::format("{:.1f}px", center.y - size * 0.5f));
            SetProperty(element, "width", std::format("{:.1f}px", size));
            SetProperty(element, "height", std::format("{:.1f}px", size));
        };
        for (int segment = 0; segment < Gameplay::WeaponWheelSegmentCount; ++segment)
        {
            const auto index = static_cast<std::size_t>(segment);
            const float lift = wheel->lifts[index];
            const float reveal = Gameplay::CalculateSegmentReveal(*wheel, segment);
            const glm::vec2 direction = Gameplay::CalculateSegmentDirection(segment);
            const Gameplay::WeaponWheelSegmentState state = Gameplay::FindSegmentState(registry, gameplay.player, segment);

            // The icon of the weapon, grey without ammunition, not there until it is found.
            if (Rml::Element* icon = m_wheelIcons[index]; icon != nullptr)
            {
                const std::optional<Gameplay::WeaponSlot> slot = Gameplay::FindWeaponOfSegment(segment);
                const bool isShown = slot.has_value() && state != Gameplay::WeaponWheelSegmentState::Locked;
                SetVisible(icon, isShown);
                if (isShown)
                {
                    const bool isGrey = state == Gameplay::WeaponWheelSegmentState::Empty;
                    const std::string source = std::format("Icons/{}{}.png",
                                                           Gameplay::WeaponSlotNames[static_cast<std::size_t>(*slot)],
                                                           isGrey ? "Grey" : "");
                    if (icon->GetAttribute<Rml::String>("src", "") != source)
                        icon->SetAttribute("src", source);
                    const bool isFlashing = isTaken && segment == wheel->chosen;
                    const float size = 64.0f * pixel * (1.0f + 0.1f * lift + (isFlashing ? 0.15f : 0.0f));
                    place(icon, layout.center + direction * (middleRadius + 7.0f * pixel * lift), size);
                    SetOpacity(icon, reveal);
                }
            }

            // The number of its key, near the outer edge, a little before the middle of the segment (counter-clockwise).
            if (Rml::Element* number = m_wheelNumbers[index]; number != nullptr)
            {
                const float angle = 2.0f * std::numbers::pi_v<float> * (static_cast<float>(segment) - 0.33f) /
                                    Gameplay::WeaponWheelSegmentCount;
                const glm::vec2 numberDirection(std::sin(angle), -std::cos(angle));
                const float radius = (layout.outerRadius - 14.0f * layout.pixelSize) * scale + 7.0f * pixel * lift;
                place(number, layout.center + numberDirection * radius, 12.0f * pixel);
                SetProperty(number, "font-size", std::format("{:.1f}px", 10.0f * pixel));
                SetProperty(number, "line-height", std::format("{:.1f}px", 12.0f * pixel));
                SetOpacity(number, reveal * (state == Gameplay::WeaponWheelSegmentState::Locked ? 0.45f : 0.9f));
            }
        }

        // The ammunition of the weapon chosen, in the middle; nothing for the axe, an empty segment or a weapon never found.
        const std::optional<Gameplay::WeaponSlot> chosenSlot = Gameplay::FindWeaponOfSegment(wheel->chosen);
        const std::optional<Gameplay::AmmoType> ammoType =
            chosenSlot.has_value() && Gameplay::FindSegmentState(registry, gameplay.player, wheel->chosen) !=
                                          Gameplay::WeaponWheelSegmentState::Locked
                ? Gameplay::FindAmmoOfWeapon(*chosenSlot)
                : std::nullopt;
        const auto* ammo = registry.try_get<Gameplay::Ammo>(gameplay.player);
        SetVisible(m_wheelAmmo, ammoType.has_value() && ammo != nullptr);
        if (ammoType.has_value() && ammo != nullptr && m_wheelAmmo != nullptr)
        {
            const std::string source =
                std::format("Icons/{}.png", Gameplay::AmmoTypeNames[static_cast<std::size_t>(*ammoType)]);
            if (m_wheelAmmoIcon != nullptr && m_wheelAmmoIcon->GetAttribute<Rml::String>("src", "") != source)
                m_wheelAmmoIcon->SetAttribute("src", source);
            if (m_wheelAmmoNumber != nullptr)
                m_wheelAmmoNumber->SetInnerRML(std::to_string(Gameplay::GetAmmo(*ammo, *ammoType)));
            SetProperty(m_wheelAmmo, "left", std::format("{:.1f}px", layout.center.x - layout.innerRadius));
            SetProperty(m_wheelAmmo, "top", std::format("{:.1f}px", layout.center.y - 25.0f * pixel));
            SetProperty(m_wheelAmmo, "width", std::format("{:.1f}px", 2.0f * layout.innerRadius));
            SetProperty(m_wheelAmmo, "height", std::format("{:.1f}px", 50.0f * pixel));
            SetProperty(m_wheelAmmo, "font-size", std::format("{:.1f}px", 32.0f * pixel));
            const std::string iconSize = std::format("{:.1f}px", 38.0f * pixel);
            SetProperty(m_wheelAmmoIcon, "width", iconSize);
            SetProperty(m_wheelAmmoIcon, "height", iconSize);
        }
    }

    void HUD::UpdateDamageArcs(float yaw, float radius, float deltaTime)
    {
        // Where the player looks and their right, along the ground (yaw 0 looks along -Z, a positive yaw turns left; see
        // LookAngles).
        const glm::vec3 forward(-std::sin(yaw), 0.0f, -std::cos(yaw));
        const glm::vec3 right(std::cos(yaw), 0.0f, -std::sin(yaw));

        for (DamageArc& arc : m_damageArcs)
        {
            arc.age += deltaTime;
            if (arc.element == nullptr)
                continue;

            if (arc.age >= DamageArcDuration)
            {
                SetProperty(arc.element, "opacity", "0");
                continue;
            }

            // The angle of the blow on the screen, clockwise from straight up: up is in front of the player, right is to
            // their right, down is behind them. The arc is pushed up from the middle by the radius, then turned by that
            // angle around the middle (a CSS transform list applies from right to left).
            const float angle = glm::degrees(std::atan2(glm::dot(arc.direction, right), glm::dot(arc.direction, forward)));
            SetProperty(arc.element, "transform", std::format("rotate({:.1f}deg) translateY({:.2f}px)", angle, -radius));
            SetOpacity(arc.element, 1.0f - arc.age / DamageArcDuration);
        }
    }

    void HUD::UpdateCrosshair(const Gameplay::GameplayState& gameplay, const entt::registry& registry, float circleRadius,
                              bool isCircleShown, bool isShotgun, float pixelsPerDp, float deltaTime)
    {
        const auto& weapon = registry.get<Gameplay::Weapon>(gameplay.player);
        const Gameplay::CrosshairSettings& settings = weapon.crosshair;

        // The markers and the pulse react to the counts of the weapon (see Weapon::hitCount).
        m_secondsSinceHit += deltaTime;
        m_secondsSinceKill += deltaTime;
        if (weapon.hitCount != m_seenHitCount)
        {
            m_seenHitCount = weapon.hitCount;
            m_secondsSinceHit = 0.0f;
        }
        if (weapon.killCount != m_seenKillCount)
        {
            m_seenKillCount = weapon.killCount;
            m_secondsSinceKill = 0.0f;

            // A kill by the shotgun throws its corners out.
            if (isShotgun)
                m_cornerKickVelocity += settings.killKick;
        }

        // A new shot kicks the pulse; the spring brings the circle back to the spread. Every pellet of it that hit
        // something with health gets a dot where it flew (the oldest dots are taken when all are in use).
        if (weapon.shotCount != m_seenShotCount)
        {
            m_seenShotCount = weapon.shotCount;
            m_pulseVelocity += settings.pulseKick;
            for (const Gameplay::PelletTrace& pellet : weapon.lastShotPellets)
            {
                if (!pellet.hasHitEntity || !isShotgun)
                    continue;
                PelletDot& dot = m_pelletDots[m_nextPelletDot];
                m_nextPelletDot = (m_nextPelletDot + 1) % m_pelletDots.size();
                dot.offset = pellet.spreadOffset;
                dot.age = 0.0f;
            }
        }
        Core::UpdateDampedSpring(m_pulse, m_pulseVelocity, settings.pulseStiffness, deltaTime);
        Core::UpdateDampedSpring(m_cornerKick, m_cornerKickVelocity, settings.killStiffness, deltaTime);
        UpdateCorners(isShotgun ? &settings : nullptr, circleRadius, pixelsPerDp);
        UpdatePelletDots(settings, isShotgun && m_gameplayOptions.areHitMarkersShown, circleRadius, pixelsPerDp, deltaTime);

        const std::string color = ToRCSSColor(GetCrosshairColor(settings.color));

        // The circle: a square box with a border, rounded into a ring. The middle of its border lies on the radius, so
        // the box is 2 * radius - thickness wide inside the border and starts half a border outside the radius.
        if (m_crosshairCircle != nullptr)
        {
            SetVisible(m_crosshairCircle, isCircleShown);
            const float thickness = settings.circleThickness * pixelsPerDp;
            const float outerRadius = circleRadius + thickness * 0.5f;
            SetProperty(m_crosshairCircle, "width", ToPixels(2.0f * circleRadius - thickness));
            SetProperty(m_crosshairCircle, "height", ToPixels(2.0f * circleRadius - thickness));
            SetProperty(m_crosshairCircle, "left", ToPixels(-outerRadius));
            SetProperty(m_crosshairCircle, "top", ToPixels(-outerRadius));
            SetProperty(m_crosshairCircle, "border-width", ToPixels(thickness));
            SetProperty(m_crosshairCircle, "border-color", color);
            SetProperty(m_crosshairCircle, "border-radius", ToPixels(outerRadius));
        }

        // The dot, with the dark outline as its border (outside its radius).
        if (m_crosshairDot != nullptr)
        {
            const float dotRadius = settings.dotRadius * pixelsPerDp;
            const float outline = settings.outlineThickness * pixelsPerDp;
            SetProperty(m_crosshairDot, "width", ToPixels(2.0f * dotRadius));
            SetProperty(m_crosshairDot, "height", ToPixels(2.0f * dotRadius));
            SetProperty(m_crosshairDot, "left", ToPixels(-dotRadius - outline));
            SetProperty(m_crosshairDot, "top", ToPixels(-dotRadius - outline));
            SetProperty(m_crosshairDot, "border-width", ToPixels(outline));
            SetProperty(m_crosshairDot, "border-color", ToRCSSColor(settings.outlineColor));
            SetProperty(m_crosshairDot, "border-radius", ToPixels(dotRadius + outline));
            SetProperty(m_crosshairDot, "background-color", color);
        }

        // The line markers are the axe's. A kill marker covers a hit marker of the same blow. None without them in the
        // options.
        if (isShotgun || !m_gameplayOptions.areHitMarkersShown)
            UpdateMarker(nullptr, 0.0f, circleRadius, pixelsPerDp);
        else if (m_secondsSinceKill < settings.killMarker.duration)
            UpdateMarker(&settings.killMarker, m_secondsSinceKill, circleRadius, pixelsPerDp);
        else if (m_secondsSinceHit < settings.hitMarker.duration)
            UpdateMarker(&settings.hitMarker, m_secondsSinceHit, circleRadius, pixelsPerDp);
        else
            UpdateMarker(nullptr, 0.0f, circleRadius, pixelsPerDp);
    }

    void HUD::SetGameplayOptions(const GameplayOptions& options)
    {
        m_gameplayOptions = options;
    }

    glm::vec4 HUD::GetCrosshairColor(const glm::vec4& tuned) const
    {
        // The color of the options, as opaque as the tuned one.
        return {UI::GetCrosshairColor(m_gameplayOptions.crosshairColor), tuned.a};
    }

    void HUD::UpdateCorners(const Gameplay::CrosshairSettings* settings, float circleRadius, float pixelsPerDp)
    {
        for (Corner& corner : m_corners)
            SetVisible(corner.element, settings != nullptr);
        if (settings == nullptr)
            return;

        // Every corner is drawn as the top right one and turned by a quarter more for each next corner clockwise. Its two
        // arms leave its point (the element itself) towards the middle, cornerAngle apart and even about the diagonal:
        // the diagonal towards the middle is at 135 degrees (x right, y down, angles clockwise as in RCSS), so with 120
        // degrees the arms go at 75 (down, a little right) and 195 (left, a little up).
        const float length = settings->cornerLength * pixelsPerDp;
        const float thickness = settings->cornerThickness * pixelsPerDp;
        const float outline = settings->outlineThickness * pixelsPerDp;
        const float halfAngle = settings->cornerAngle * 0.5f;
        const std::array<float, 2> armAngles = {135.0f - glm::degrees(halfAngle), 135.0f + glm::degrees(halfAngle)};

        // How far the point is from the middle. Along an arm the distance to the middle shrinks by cos(halfAngle) per
        // pixel, so the end of an arm is length * cos(halfAngle) closer than the point: putting the point that much (and
        // half a thickness) beyond the circle keeps the whole mark outside it, and every pellet between the marks. A kill
        // pushes it further out along the diagonal.
        const float distance = circleRadius + thickness * 0.5f + length * std::cos(halfAngle) + m_cornerKick * pixelsPerDp;
        const float along = distance / std::numbers::sqrt2_v<float>;
        constexpr std::array<glm::vec2, 4> Diagonals = {glm::vec2(1.0f, -1.0f), glm::vec2(1.0f, 1.0f),
                                                        glm::vec2(-1.0f, 1.0f), glm::vec2(-1.0f, -1.0f)};
        const std::string barColor = ToRCSSColor(GetCrosshairColor(settings->color));
        const std::string outlineColor = ToRCSSColor(settings->outlineColor);

        // An arm is a bar from the point, turned to its angle around the point. It starts half a thickness behind the
        // point, so the two arms overlap there and their joint has no notch; the outline is the same bar grown by its
        // width on every side, turned around the same point.
        const auto placeArm = [](Rml::Element* element, float angle, float length, float thickness, float grow)
        {
            const float back = thickness * 0.5f + grow;
            SetProperty(element, "left", ToPixels(-back));
            SetProperty(element, "top", ToPixels(-thickness * 0.5f - grow));
            SetProperty(element, "width", ToPixels(length + back + grow));
            SetProperty(element, "height", ToPixels(thickness + 2.0f * grow));
            SetProperty(element, "transform-origin", std::format("{:.2f}px 50%", back));
            SetProperty(element, "transform", std::format("rotate({:.1f}deg)", angle));
        };
        for (std::size_t index = 0; index < m_corners.size(); ++index)
        {
            Corner& corner = m_corners[index];
            const glm::vec2 position = Diagonals[index] * along;
            SetProperty(corner.element, "left", ToPixels(position.x));
            SetProperty(corner.element, "top", ToPixels(position.y));
            SetProperty(corner.element, "transform", std::format("rotate({}deg)", 90 * index));
            for (std::size_t arm = 0; arm < armAngles.size(); ++arm)
            {
                placeArm(corner.outlines[arm], armAngles[arm], length, thickness, outline);
                SetProperty(corner.outlines[arm], "background-color", outlineColor);
                placeArm(corner.bars[arm], armAngles[arm], length, thickness, 0.0f);
                SetProperty(corner.bars[arm], "background-color", barColor);
            }
        }
    }

    void HUD::UpdatePelletDots(const Gameplay::CrosshairSettings& settings, bool isShown, float circleRadius,
                               float pixelsPerDp, float deltaTime)
    {
        const float radius = settings.pelletHitRadius * pixelsPerDp;
        const float outline = settings.outlineThickness * pixelsPerDp;
        for (PelletDot& dot : m_pelletDots)
        {
            dot.age += deltaTime;
            const bool isAlive = isShown && dot.age < settings.pelletHitDuration;
            SetVisible(dot.element, isAlive);
            if (!isAlive)
                continue;

            // Full for the first third of its time, then fading out evenly.
            const float progress = dot.age / settings.pelletHitDuration;
            const float opacity = glm::clamp((1.0f - progress) * 1.5f, 0.0f, 1.0f);
            const glm::vec2 center = dot.offset * circleRadius;
            SetProperty(dot.element, "left", ToPixels(center.x - radius - outline));
            SetProperty(dot.element, "top", ToPixels(center.y - radius - outline));
            SetProperty(dot.element, "width", ToPixels(2.0f * radius));
            SetProperty(dot.element, "height", ToPixels(2.0f * radius));
            SetProperty(dot.element, "border-width", ToPixels(outline));
            SetProperty(dot.element, "border-color", ToRCSSColor(settings.outlineColor));
            SetProperty(dot.element, "border-radius", ToPixels(radius + outline));
            SetProperty(dot.element, "background-color", ToRCSSColor(settings.pelletHitColor));
            SetOpacity(dot.element, opacity);
        }
    }

    void HUD::UpdateMarker(const Gameplay::HitMarkerSettings* settings, float secondsSinceStart, float circleRadius,
                           float pixelsPerDp)
    {
        if (settings == nullptr)
        {
            for (Rml::Element* marker : m_markers)
                SetVisible(marker, false);
            return;
        }

        // How far through the marker it is, 0 to 1. It moves fast at first and slows down at the end (ease-out: 1 - (1 -
        // t)^2), which reads as a quick flick rather than a slide, and fades out evenly.
        const float progress = glm::clamp(secondsSinceStart / settings->duration, 0.0f, 1.0f);
        const float eased = 1.0f - (1.0f - progress) * (1.0f - progress);
        glm::vec4 color = settings->color;
        color.a *= 1.0f - progress;

        // Every line starts at the middle of the screen; its transform turns it to its diagonal and pushes it out to
        // where its inner end is.
        const float innerDistance = circleRadius + (settings->startGap + settings->travelDistance * eased) * pixelsPerDp;
        const float thickness = settings->thickness * pixelsPerDp;
        for (std::size_t index = 0; index < m_markers.size(); ++index)
        {
            Rml::Element* marker = m_markers[index];
            if (marker == nullptr)
                continue;

            SetVisible(marker, true);
            SetProperty(marker, "width", ToPixels(settings->lineLength * pixelsPerDp));
            SetProperty(marker, "height", ToPixels(thickness));
            SetProperty(marker, "margin-top", ToPixels(-thickness * 0.5f));
            SetProperty(marker, "background-color", ToRCSSColor(color));
            SetProperty(marker, "transform", std::format("rotate({:.1f}deg) translateX({:.2f}px)", MarkerAngles[index],
                                                         innerDistance));
        }
    }
}
