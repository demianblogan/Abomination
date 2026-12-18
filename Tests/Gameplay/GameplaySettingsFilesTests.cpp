#include "Gameplay/GameplaySettingsFiles.h"

#include "Core/Files/SettingsFile.h"
#include "Gameplay/GameplayState.h"
#include "Gameplay/Player/DamageReaction.h"
#include "Gameplay/Player/LandingDip.h"
#include "Gameplay/Weapons/Axe.h"
#include "Gameplay/Weapons/ViewRecoil.h"
#include "Gameplay/Weapons/Weapon.h"
#include "Gameplay/Weapons/WeaponViewModel.h"

#include <entt/entt.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <string>

namespace Abomination::Gameplay
{
    namespace
    {
        // A player with the components their settings live in, without the models and sounds of the real one.
        struct PlayerWorld
        {
            entt::registry registry;
            GameplayState gameplay;

            PlayerWorld()
            {
                gameplay.player = registry.create();
                registry.emplace<LandingDip>(gameplay.player);
                registry.emplace<DamageReaction>(gameplay.player);
                registry.emplace<Weapon>(gameplay.player);
                registry.emplace<ViewRecoil>(gameplay.player);
                registry.emplace<WeaponViewModel>(gameplay.player);
                registry.emplace<Axe>(gameplay.player);
            }
        };
    }

    // The tuning saved from the Player window comes back when the game starts again.
    TEST(GameplaySettingsFiles, PlayerReadsBackWhatItWrites)
    {
        PlayerWorld saved;
        saved.gameplay.movementSettings.maxSpeed = 9.5f;
        saved.registry.get<Weapon>(saved.gameplay.player).settings.spreadAngle = glm::radians(6.0f);
        saved.registry.get<Weapon>(saved.gameplay.player).crosshair.killMarker.thickness = 3.5f;
        saved.registry.get<WeaponViewModel>(saved.gameplay.player).slots[0].offset = {0.25f, -0.3f, -0.7f};
        saved.registry.get<Axe>(saved.gameplay.player).settings.swings[1].strike.offset = {0.1f, -0.2f, 0.05f};
        Core::SettingsFile savedFile;
        BindPlayerSettings(savedFile, saved.gameplay, saved.registry);
        const std::string text = savedFile.Write();
        EXPECT_NE(text.find("shot.spread = 6"), std::string::npos) << "angles are written in degrees";

        PlayerWorld loaded;
        Core::SettingsFile loadedFile;
        BindPlayerSettings(loadedFile, loaded.gameplay, loaded.registry);
        const auto read = loadedFile.Read(text);
        ASSERT_TRUE(read.has_value()) << read.error();
        EXPECT_FLOAT_EQ(loaded.gameplay.movementSettings.maxSpeed, 9.5f);
        EXPECT_NEAR(loaded.registry.get<Weapon>(loaded.gameplay.player).settings.spreadAngle, glm::radians(6.0f), 1e-6f);
        EXPECT_FLOAT_EQ(loaded.registry.get<Weapon>(loaded.gameplay.player).crosshair.killMarker.thickness, 3.5f);
        EXPECT_EQ(loaded.registry.get<WeaponViewModel>(loaded.gameplay.player).slots[0].offset, glm::vec3(0.25f, -0.3f, -0.7f))
            << "every weapon is held its own way";
        EXPECT_EQ(loaded.registry.get<Axe>(loaded.gameplay.player).settings.swings[1].strike.offset,
                  glm::vec3(0.1f, -0.2f, 0.05f));
    }

    TEST(GameplaySettingsFiles, EnemiesAndWorldReadBackWhatTheyWrite)
    {
        GameplayState saved;
        saved.dogSettings.runSpeed = 11.0f;
        saved.maximumCorpses = 3;
        saved.physicsSettings.gravity = 12.5f;
        saved.shells.settings.windowOffset.z = 0.2f;
        Core::SettingsFile savedEnemies;
        BindEnemySettings(savedEnemies, saved);
        Core::SettingsFile savedWorld;
        BindWorldSettings(savedWorld, saved);

        GameplayState loaded;
        Core::SettingsFile loadedEnemies;
        BindEnemySettings(loadedEnemies, loaded);
        Core::SettingsFile loadedWorld;
        BindWorldSettings(loadedWorld, loaded);
        ASSERT_TRUE(loadedEnemies.Read(savedEnemies.Write()).has_value());
        ASSERT_TRUE(loadedWorld.Read(savedWorld.Write()).has_value());
        EXPECT_FLOAT_EQ(loaded.dogSettings.runSpeed, 11.0f);
        EXPECT_EQ(loaded.maximumCorpses, 3);
        EXPECT_FLOAT_EQ(loaded.physicsSettings.gravity, 12.5f);
        EXPECT_FLOAT_EQ(loaded.shells.settings.windowOffset.z, 0.2f);
    }
}
