#pragma once

#include <entt/entt.hpp>

namespace Abomination::Gameplay
{
    struct Effects;
    struct Crows;
    struct FogWispSettings;
    struct WindLitterSettings;
    struct Shells;
}

namespace Abomination::Physics
{
    struct PhysicsSettings;
}

namespace Abomination::World
{
    struct CollisionDebugSettings;
}

namespace Abomination::UI
{
    // The World window of the debug overlay (World in the menu bar): what belongs to the world, not to the player or an
    // enemy, a tab per topic:
    //   Physics - the gravity, the boxes of the colliders, and whether the free-fly camera (F2) goes through walls;
    //   Effects - the particles of shots (sparks, dust, blood), the muzzle flash and smoke, the marks on walls;
    //   Wind    - the wisps of fog and the leaves the wind carries, the crows;
    //   Shells  - how the spent shells fly, bounce, lie and smoke.
    // "Reset" on a tab brings back the defaults of that tab; "Save world" under the tabs sets isSaveRequested: the
    // tuning goes into Assets/Settings/World.settings.
    //
    // Draws the window while *isOpen is true; its close button sets *isOpen to false.
    void DrawWorldWindow(bool* isOpen, Physics::PhysicsSettings& physicsSettings,
                         World::CollisionDebugSettings& collisionSettings, Gameplay::Effects& effects, Gameplay::Shells& shells,
                         Gameplay::FogWispSettings& fogWisps, Gameplay::WindLitterSettings& litter,
                         Gameplay::Crows& crows,
                         entt::registry& registry, bool& isSaveRequested);
}
