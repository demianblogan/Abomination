#include "Gameplay/Weapons/WeaponViewModel.h"

#include <glm/vec4.hpp>
#include <gtest/gtest.h>

namespace Abomination::Gameplay
{
    namespace
    {
        // Where the middle of the model (its origin) ends up relative to the eyes.
        glm::vec3 GetModelPosition(const WeaponViewModel& weaponViewModel)
        {
            return glm::vec3(CalculateWeaponViewModelMatrix(weaponViewModel) * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
        }
    }

    TEST(WeaponViewModel, UsesOffsetAsItIs)
    {
        const WeaponViewModel weaponViewModel{.offset = {0.2f, -0.1f, -0.5f}};

        EXPECT_EQ(GetModelPosition(weaponViewModel), glm::vec3(0.2f, -0.1f, -0.5f));
    }

    // A positive pitch raises the front of the model (-Z, forward) around its middle.
    TEST(WeaponViewModel, PitchRaisesTheFront)
    {
        WeaponViewModel weaponViewModel{.offset = {0.2f, -0.1f, -0.5f}};
        weaponViewModel.rotation = {glm::radians(90.0f), 0.0f, 0.0f};

        const glm::vec3 front(CalculateWeaponViewModelMatrix(weaponViewModel) * glm::vec4(0.0f, 0.0f, -0.1f, 1.0f));
        EXPECT_NEAR(front.x, 0.2f, 1e-5f);
        EXPECT_NEAR(front.y, 0.0f, 1e-5f);
        EXPECT_NEAR(front.z, -0.5f, 1e-5f);
    }

    // The weapon of a slot comes into the hands as it is held: its position, turn, field of view and hands.
    TEST(WeaponViewModel, ShowsTheWeaponOfASlot)
    {
        WeaponViewModel weaponViewModel;
        weaponViewModel.slots[static_cast<std::size_t>(WeaponSlot::Axe)] = {
            .offset = {0.2f, -0.2f, -0.6f}, .rotation = {1.0f, 0.5f, 3.0f}, .verticalFOV = 0.7f, .hasHands = false};

        ShowWeaponSlot(weaponViewModel, WeaponSlot::Axe);

        EXPECT_EQ(weaponViewModel.slot, WeaponSlot::Axe);
        EXPECT_EQ(weaponViewModel.offset, glm::vec3(0.2f, -0.2f, -0.6f));
        EXPECT_EQ(weaponViewModel.rotation, glm::vec3(1.0f, 0.5f, 3.0f));
        EXPECT_FLOAT_EQ(weaponViewModel.verticalFOV, 0.7f);
        EXPECT_FALSE(weaponViewModel.hasHands);
    }

    // A switch ends the cycle of the pump: the next weapon does not come up turned to the chest.
    TEST(WeaponViewModel, ASwitchEndsThePump)
    {
        WeaponViewModel weaponViewModel;
        weaponViewModel.pump.secondsSinceShot = 0.2f;
        weaponViewModel.pump.turn = 0.5f;
        weaponViewModel.flashTimeLeft = 0.05f;

        SwapWeaponViewModel(weaponViewModel, WeaponSlot::Axe);

        EXPECT_EQ(weaponViewModel.pump.turn, 0.0f);
        EXPECT_GT(weaponViewModel.pump.secondsSinceShot, 100.0f);
        EXPECT_LE(weaponViewModel.flashTimeLeft, 0.0f);
    }
}
