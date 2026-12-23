#include "Gameplay/Effects/WorldSounds.h"
#include "World/CollisionBrush.h"

#include <gtest/gtest.h>

#include <vector>

namespace Abomination::Gameplay
{
    TEST(WorldSounds, OpennessGoesFromTheYardIntoTheHall)
    {
        // A floor, a hall east of x = 0 under a roof 5 m high, and its west wall with a gate 6 m wide around z = 0.
        const std::vector<World::CollisionBrush> brushes = {
            World::CreateBoxCollisionBrush({0.0, -1.0, 0.0}, {100.0, 1.0, 100.0}),
            World::CreateBoxCollisionBrush({50.0, 6.0, 0.0}, {50.0, 1.0, 50.0}),
            World::CreateBoxCollisionBrush({0.2, 2.5, 26.5}, {0.2, 2.5, 23.5}),
            World::CreateBoxCollisionBrush({0.2, 2.5, -26.5}, {0.2, 2.5, 23.5})};
        const World::BrushSet walls{brushes};

        EXPECT_FLOAT_EQ(CalculateOpenness(walls, {-20.0f, 1.7f, 0.0f}), 1.0f);
        EXPECT_FLOAT_EQ(CalculateOpenness(walls, {30.0f, 1.7f, 0.0f}), 0.0f);
        // Close to the wall outside it is still outdoors, close to it inside still indoors.
        EXPECT_FLOAT_EQ(CalculateOpenness(walls, {-1.0f, 1.7f, 20.0f}), 1.0f);
        EXPECT_FLOAT_EQ(CalculateOpenness(walls, {1.5f, 1.7f, 20.0f}), 0.0f);
        // In the gate: in between.
        const float inGate = CalculateOpenness(walls, {0.2f, 1.7f, 0.0f});
        EXPECT_GT(inGate, 0.0f);
        EXPECT_LT(inGate, 1.0f);
    }

    TEST(WorldSounds, TheNearestFiresAreHeardABonfireOnce)
    {
        // Two flames of one bonfire, a torch, one too far away, and one more torch.
        const std::vector<FirePlace> fires = {{.position = {5.0f, 0.0f, 0.0f}}, {.position = {5.3f, 0.0f, 0.0f}},
                                              {.position = {0.0f, 0.0f, 3.0f}}, {.position = {40.0f, 0.0f, 0.0f}},
                                              {.position = {0.0f, 0.0f, -9.0f}}};
        EXPECT_EQ(ChooseFires(fires, glm::vec3(0.0f), 16.0f, 1.5f, 4), (std::vector<std::size_t>{2, 0, 4}));
        EXPECT_EQ(ChooseFires(fires, glm::vec3(0.0f), 16.0f, 1.5f, 1), (std::vector<std::size_t>{2}));
    }

    TEST(WorldSounds, ASoundingFireKeepsItsPlace)
    {
        // The other one is a little nearer, but not by enough to take over.
        const std::vector<FirePlace> fires = {{.position = {5.0f, 0.0f, 0.0f}, .isSounding = true},
                                              {.position = {-4.8f, 0.0f, 0.0f}}};
        EXPECT_EQ(ChooseFires(fires, glm::vec3(0.0f), 16.0f, 1.5f, 1), (std::vector<std::size_t>{0}));
    }

    TEST(WorldSounds, TheReachEndsInSilence)
    {
        EXPECT_FLOAT_EQ(CalculateReachFade(0.0f, 10.0f), 1.0f);
        EXPECT_FLOAT_EQ(CalculateReachFade(6.0f, 10.0f), 1.0f);
        EXPECT_NEAR(CalculateReachFade(8.0f, 10.0f), 0.5f, 1e-5f);
        EXPECT_FLOAT_EQ(CalculateReachFade(10.0f, 10.0f), 0.0f);
    }
}
