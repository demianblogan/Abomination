#pragma once

namespace Abomination::Gameplay
{
    struct ViewRecoil;
    struct Weapon;
    struct WeaponViewModel;
}

namespace Abomination::UI
{
    // The tabs of the shotgun in the Player window of the debug overlay, to balance it and make it feel right while
    // playing:
    //   Shot      - pellets, spread, range, rhythm, damage;
    //   Crosshair - the circle, the dot and the hit and kill markers;
    //   Recoil    - how hard a shot jerks the view and the weapon in the hands;
    //   In hands  - where the weapon is held and drawn, and how it breathes, swings, lags and dips.
    // "Reset" on a tab brings back the defaults of that tab.
    //
    // Adds the tabs to the tab bar that is open (between ImGui::BeginTabBar and EndTabBar of the caller).
    void DrawWeaponTabs(Gameplay::Weapon& weapon, Gameplay::ViewRecoil& viewRecoil, Gameplay::WeaponViewModel& weaponViewModel);
}
