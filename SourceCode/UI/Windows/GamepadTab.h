#pragma once

namespace Abomination::Gameplay
{
    struct StickLookSettings;
    struct Vibration;
}

namespace Abomination::UI
{
    // The Gamepad tab of the Player window: how strongly the gamepad vibrates at every event, a slider and a Try button
    // each, and how the right stick turns the view.
    void DrawGamepadTab(Gameplay::Vibration& vibration, Gameplay::StickLookSettings& stickLook);
}
