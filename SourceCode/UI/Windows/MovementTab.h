#pragma once

namespace Abomination::Gameplay
{
    struct LandingDip;
}

namespace Abomination::Physics
{
    struct CharacterBody;
    struct MovementSettings;
    struct PhysicsSettings;
}

namespace Abomination::UI
{
    // The Movement tab of the Player window of the debug overlay: a speedometer and the state of the player, and sliders
    // for every movement setting and for the dip of the view after a landing, to find values that feel right while
    // playing. The gravity is in the World window (it pulls everything, not only the player); here it only gives the
    // height of a jump. "Reset" brings back the default values.
    //
    // Adds its contents to the tab that is open.
    void DrawMovementTab(Physics::MovementSettings& movementSettings, const Physics::PhysicsSettings& physicsSettings,
                         Gameplay::LandingDip& landingDip, const Physics::CharacterBody& playerBody);
}
