#pragma once

namespace Abomination::Gameplay
{
    struct AimAssist;
    struct StickLookSettings;
    struct Vibration;
}

namespace Abomination::UI
{
    // The Gamepad tab of the Player window: how strongly the gamepad vibrates at every event, a slider and a Try button
    // each, how the right stick turns the view, and how much it is helped to aim.
    void DrawGamepadTab(Gameplay::Vibration& vibration, Gameplay::StickLookSettings& stickLook,
                        Gameplay::AimAssist& aimAssist);
}
