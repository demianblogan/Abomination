#pragma once

#include <entt/entt.hpp>

namespace Abomination::Core
{
    class SettingsFile;
}

namespace Abomination::Gameplay
{
    struct GameplayState;

    // The gameplay settings files (Assets/Settings/*.settings, see Core::SettingsFile): what the Player, Enemies and World
    // windows of the debug overlay tune and their Save buttons keep, so the game starts with it. Only the tuning: what
    // the game changes as it goes (health, ammunition, the position) and the debug switches (invulnerable, frozen dogs,
    // the pellet lines, the senses) are left out.

    // Player.settings: how the gamepad vibrates and turns the view, how the player moves and lands, how a blow
    // shakes them, and the shotgun in their hands: the shot, the pump, the crosshair
    // and its hit markers, the recoil, where the weapon is held and how it moves.
    // The components are those of gameplay.player, which must exist.
    void BindPlayerSettings(Core::SettingsFile& file, GameplayState& gameplay, entt::registry& registry);

    // Enemies.settings: how a dog sees, hears, moves, barks, bites and leaps; how many bodies and gibs stay.
    void BindEnemySettings(Core::SettingsFile& file, GameplayState& gameplay);

    // World.settings: the gravity, the effects of shots and the spent shells.
    void BindWorldSettings(Core::SettingsFile& file, GameplayState& gameplay);
}
