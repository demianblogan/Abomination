#include "Gameplay/Weapons/WeaponViewModel.h"

#include <glm/geometric.hpp>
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

namespace Abomination::Gameplay
{
    namespace
    {
        // The axe in the hands, a swing started secondsSinceSwing ago.
        WeaponViewModel MakeAxeInHands(const Axe& axe)
        {
            WeaponViewModel weaponViewModel;
            weaponViewModel.slot = WeaponSlot::Axe;
            weaponViewModel.swing = CalculateAxeSwingPose(axe.settings, axe.swingIndex, axe.secondsSinceSwing);
            return weaponViewModel;
        }
    }

    // The trail is left only by the strike: none while the axe is drawn back, none once it has faded after the blow.
    TEST(AxeTrail, OnlyTheStrikeLeavesIt)
    {
        Axe axe;
        const AxeSettings& settings = axe.settings;
        axe.swingIndex = 0;

        axe.secondsSinceSwing = settings.windUpDuration * 0.5f;
        EXPECT_TRUE(CalculateAxeTrail(MakeAxeInHands(axe), axe).empty()) << "drawing back";

        axe.secondsSinceSwing = settings.windUpDuration + settings.strikeDuration * 0.5f;
        EXPECT_FALSE(CalculateAxeTrail(MakeAxeInHands(axe), axe).empty()) << "striking";

        axe.secondsSinceSwing = settings.windUpDuration + settings.strikeDuration + settings.trailDuration + 0.01f;
        EXPECT_TRUE(CalculateAxeTrail(MakeAxeInHands(axe), axe).empty()) << "faded";

        axe.secondsSinceSwing = settings.windUpDuration + settings.strikeDuration * 0.5f;
        axe.settings.isTrailShown = false;
        EXPECT_TRUE(CalculateAxeTrail(MakeAxeInHands(axe), axe).empty()) << "turned off";
    }

    // Its newest end is at the blade as it is now, and it fades towards its oldest end.
    TEST(AxeTrail, StartsAtTheBladeAndFadesBehindIt)
    {
        Axe axe;
        axe.swingIndex = 0;
        axe.secondsSinceSwing = axe.settings.windUpDuration + axe.settings.strikeDuration * 0.8f;
        const WeaponViewModel weaponViewModel = MakeAxeInHands(axe);

        const std::vector<AxeTrailPoint> trail = CalculateAxeTrail(weaponViewModel, axe);
        ASSERT_GE(trail.size(), 2u);
        const glm::vec3 edgeNow(CalculateWeaponViewModelMatrix(weaponViewModel) * glm::vec4(axe.settings.trailOuter, 1.0f));
        EXPECT_LT(glm::distance(trail.back().outer, edgeNow), 1e-4f);
        EXPECT_NEAR(trail.back().opacity, axe.settings.trailOpacity, 1e-5f);
        for (std::size_t index = 1; index < trail.size(); ++index)
            EXPECT_GT(trail[index].opacity, trail[index - 1].opacity);
        EXPECT_GT(glm::distance(trail.front().outer, trail.back().outer), 0.05f) << "the blade moved";
    }

    // The shotgun leaves none.
    TEST(AxeTrail, NoneWithTheShotgun)
    {
        Axe axe;
        axe.secondsSinceSwing = axe.settings.windUpDuration + axe.settings.strikeDuration * 0.5f;
        WeaponViewModel weaponViewModel = MakeAxeInHands(axe);
        weaponViewModel.slot = WeaponSlot::Shotgun;

        EXPECT_TRUE(CalculateAxeTrail(weaponViewModel, axe).empty());
    }

    // The three moments of a flash follow each other over its time; outside of it, the nearest one.
    TEST(WeaponViewModel, TheFlashGoesThroughItsMoments)
    {
        EXPECT_EQ(CalculateMuzzleFlashMoment(0.06f, 0.06f), 0);
        EXPECT_EQ(CalculateMuzzleFlashMoment(0.03f, 0.06f), 1);
        EXPECT_EQ(CalculateMuzzleFlashMoment(0.01f, 0.06f), 2);
        EXPECT_EQ(CalculateMuzzleFlashMoment(-1.0f, 0.06f), 2);
        EXPECT_EQ(CalculateMuzzleFlashMoment(1.0f, 0.0f), 0);
    }

    // The flash is one sprite at the muzzle, a part of the sheet that stays inside it; without a shot there is none.
    TEST(WeaponViewModel, TheFlashIsAtTheMuzzle)
    {
        const Effects effects;
        WeaponViewModel weaponViewModel{.offset = {0.2f, -0.1f, -0.5f}, .muzzle = {0.0f, 0.05f, -0.6f}};
        Renderer::SpriteBatch batch;
        AddMuzzleFlash(weaponViewModel, effects, glm::mat4(1.0f), batch);
        EXPECT_TRUE(batch.GetSprites().empty());

        weaponViewModel.flashTimeLeft = effects.settings.flashDuration;
        weaponViewModel.flashIndex = MuzzleFlashCount - 1;
        AddMuzzleFlash(weaponViewModel, effects, glm::mat4(1.0f), batch);
        ASSERT_EQ(batch.GetSprites().size(), 1u);
        const Renderer::Sprite& flash = batch.GetSprites().front();
        EXPECT_NEAR(glm::distance(flash.center, glm::vec3(0.2f, -0.05f, -1.1f)), 0.0f, 1e-5f);
        EXPECT_NEAR(glm::length(flash.right), effects.settings.flashHalfSize, 1e-5f);
        // The last flash of the first moment: the top right part of the sheet.
        EXPECT_NEAR(flash.texCoordMaximum.x, 1.0f, 1e-5f);
        EXPECT_NEAR(flash.texCoordMaximum.y, 1.0f, 1e-5f);
        EXPECT_NEAR(flash.texCoordMinimum.x, 0.75f, 1e-5f);
    }
}
