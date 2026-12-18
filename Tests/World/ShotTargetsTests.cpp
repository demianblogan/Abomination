#include "World/ShotTargets.h"

#include <gtest/gtest.h>

#include <vector>

namespace Abomination::World
{
    // The props are wood, the sacks cloth; the bushes are not hit; anything else is stone.
    TEST(ShotTargets, ModelsAreMadeOfWhatTheyAre)
    {
        EXPECT_EQ(FindSurfaceOfModel("Models/Props/Barrel.glb"), Surface::Wood);
        EXPECT_EQ(FindSurfaceOfModel("Models/Props/DeadTreeSlender.glb"), Surface::Wood);
        EXPECT_EQ(FindSurfaceOfModel("Models/Props/Sacks.glb"), Surface::Cloth);
        EXPECT_EQ(FindSurfaceOfModel("Models/Props/BodySack.glb"), Surface::Body);
        EXPECT_EQ(FindSurfaceOfModel("Models/Props/DeadBushLow.glb"), std::nullopt);
        EXPECT_EQ(FindSurfaceOfModel("Models/Props/BushTall.glb"), std::nullopt);
        EXPECT_EQ(FindSurfaceOfModel("Models/Props/Well.glb"), Surface::Stone);
        EXPECT_EQ(FindSurfaceOfModel("Models/Props/LanternOut.glb"), Surface::Metal) << "a light source";
        EXPECT_EQ(FindSurfaceOfModel("Models/Props/TorchOut.glb"), Surface::Wood);
    }

    // A shot stops at a model in front of the wall, on the side of its triangle facing the shot, and takes its surface.
    TEST(ShotTargets, ShotStopsAtAModelBeforeTheWall)
    {
        // A triangle standing across the way at z = -2 (made of wood), facing +Z or -Z: either side is hit.
        const ModelHitTree models{.triangles = Baking::BoundingVolumeHierarchy(std::vector<Baking::Triangle>{
                                      {.a = {-1.0f, -1.0f, -2.0f},
                                       .b = {1.0f, -1.0f, -2.0f},
                                       .c = {0.0f, 1.0f, -2.0f},
                                       .id = static_cast<std::uint32_t>(Surface::Wood)}})};
        const TraceResult hit = TraceShot({.models = &models}, {0.0, 0.0, 0.0}, {0.0, 0.0, -10.0});

        EXPECT_NEAR(hit.fraction, 0.2, 1e-5);
        EXPECT_NEAR(hit.endPosition.z, -2.0, 1e-5);
        EXPECT_GT(hit.hitNormal.z, 0.99) << "facing the start of the shot";
        EXPECT_EQ(hit.surface, Surface::Wood);

        const TraceResult past = TraceShot({.models = &models}, {3.0, 0.0, 0.0}, {3.0, 0.0, -10.0});
        EXPECT_EQ(past.fraction, 1.0) << "beside the model";
    }
}
