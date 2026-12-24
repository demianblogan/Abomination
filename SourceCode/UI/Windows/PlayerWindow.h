#pragma once

#include <entt/entt.hpp>

namespace Abomination::Audio
{
    class AudioEngine;
}

namespace Abomination::Gameplay
{
    struct GameplayState;
}

namespace Abomination::UI
{
    // The Player window of the debug overlay (Player in the menu bar): everything about the player, a tab per topic:
    //   Character - the health, armor and ammunition, with buttons to hurt (a blow from a random side), heal and fill
    //               them up, and the values of the reaction to damage (the punch of the view, the muffle, the heartbeat);
    //   Movement  - the speedometer and the movement settings (see DrawMovementTab);
    //   Gamepad   - how strongly it vibrates at every event and how its stick turns the view (see DrawGamepadTab);
    //   Shot, Crosshair, Recoil, In hands - the shotgun (see DrawWeaponTabs).
    //
    // "Save player" under the tabs sets isSaveRequested: the tuning goes into Assets/Settings/Player.settings.
    //
    // Draws the window while *isOpen is true; its close button sets *isOpen to false.
    void DrawPlayerWindow(bool* isOpen, Gameplay::GameplayState& gameplay, entt::registry& registry,
                          Audio::AudioEngine& audio, bool& isSaveRequested);
}
