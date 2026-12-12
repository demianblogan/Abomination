#include "World/BrushGrid.h"
#include "World/CollisionTrace.h"

#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <vector>

namespace Abomination::World
{
    namespace
    {
        // A field of small boxes over 200 x 200 m (the ground plane, X and Z), some of them stacked in height, and one
        // huge flat box under all of them (a floor, larger than LargeBrushCells cells: it goes to the list of large
        // brushes).
        std::vector<CollisionBrush> MakeField()
        {
            std::vector<CollisionBrush> brushes;
            brushes.push_back(CreateBoxCollisionBrush({100.0, -1.0, 100.0}, {110.0, 1.0, 110.0}));

            std::mt19937 random(7);
            std::uniform_real_distribution<double> place(0.0, 200.0), size(0.2, 6.0), height(0.0, 8.0);
            for (int index = 0; index < 600; ++index)
                brushes.push_back(CreateBoxCollisionBrush({place(random), height(random), place(random)},
                                                          {size(random), size(random), size(random)}));
            return brushes;
        }
    }

    TEST(BrushGridTests, TracesThroughTheGridEndWhereTracesThroughAllBrushesEnd)
    {
        const std::vector<CollisionBrush> brushes = MakeField();
        const BrushGrid grid(brushes);
        ASSERT_EQ(grid.GetBrushCount(), brushes.size());

        // Long shots across the field, short steps, boxes and points, in every direction: the grid only skips brushes,
        // so every trace must end exactly where the trace through every brush ends.
        std::mt19937 random(11);
        std::uniform_real_distribution<double> place(-20.0, 220.0), height(-2.0, 12.0), step(-3.0, 3.0);
        for (int index = 0; index < 2000; ++index)
        {
            const glm::dvec3 start(place(random), height(random), place(random));
            const glm::dvec3 end = index % 2 == 0 ? glm::dvec3(place(random), height(random), place(random))
                                                  : start + glm::dvec3(step(random), step(random), step(random));
            const glm::dvec3 halfExtents = index % 3 == 0 ? glm::dvec3(0.0) : glm::dvec3(0.5, 0.875, 0.5);

            const TraceResult all = TraceBox(CollisionWorld(brushes), start, end, halfExtents);
            const TraceResult near = TraceBox(CollisionWorld(BrushSet(brushes, &grid)), start, end, halfExtents);
            EXPECT_EQ(near.fraction, all.fraction) << "trace " << index;
            EXPECT_EQ(near.hitNormal, all.hitNormal) << "trace " << index;
            EXPECT_EQ(near.startsInSolid, all.startsInSolid) << "trace " << index;
        }
    }

    TEST(BrushGridTests, AShortWayGathersOnlyTheBrushesNearItAndEveryOneOnce)
    {
        const std::vector<CollisionBrush> brushes = MakeField();
        const BrushGrid grid(brushes);

        std::vector<std::uint32_t> found;
        grid.GatherBrushesNearWay({50.0, 1.0, 50.0}, {51.0, 1.0, 50.0}, glm::dvec3(0.5), SurfaceEpsilon, found);

        // The floor is always there (a large brush), and far fewer than all brushes.
        ASSERT_FALSE(found.empty());
        EXPECT_EQ(found.front(), 0u);
        EXPECT_LT(found.size(), brushes.size() / 10);

        // Sorted, no copies.
        for (std::size_t index = 1; index < found.size(); ++index)
            EXPECT_LT(found[index - 1], found[index]);
    }

    TEST(BrushGridTests, AWayOutsideTheGridGathersOnlyTheLargeBrushes)
    {
        const std::vector<CollisionBrush> brushes = MakeField();
        const BrushGrid grid(brushes);

        std::vector<std::uint32_t> found;
        grid.GatherBrushesNearWay({-500.0, 0.0, -500.0}, {-400.0, 0.0, -450.0}, glm::dvec3(0.5), SurfaceEpsilon, found);
        EXPECT_EQ(found, std::vector<std::uint32_t>{0u});
    }

    TEST(BrushGridTests, AnEmptyListMakesAnEmptyGrid)
    {
        const BrushGrid grid(std::span<const CollisionBrush>{});
        std::vector<std::uint32_t> found{1, 2, 3};
        grid.GatherBrushesNearWay({0.0, 0.0, 0.0}, {1.0, 0.0, 0.0}, glm::dvec3(0.0), 0.0, found);
        EXPECT_TRUE(found.empty());
    }
}
