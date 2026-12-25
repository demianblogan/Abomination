#pragma once

#include "Core/Math/BoundingBox.h"
#include "World/CollisionBrush.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <span>
#include <vector>

// A grid over the level seen from above, so a trace tries only the brushes near its way instead of all of them.
//
// A large level has tens of thousands of brushes (the ground alone is cut into triangles), and a trace used to test the
// box around every one of them: shots, the sight of the dogs, every step of every character. The grid lays square cells
// of CellSize over the ground plane (game X and Z; Y is up, and levels are wide, not tall) and keeps in every cell the
// brushes whose bounding box reaches into it. A trace then looks only at the cells its way crosses:
//
//        Z
//        ^   . . . . . . . .
//        |   . . . . . # # .      # the cells a way from S to E crosses, widened by the size of the box: their
//        |   . . . # # # . .        brushes are tested, the rest of the level is not even looked at
//        |   . # # # . . . .
//        |   S # . . . . . .
//        +------------------> X
//
// Brushes larger than LargeBrushCells cells across (the box of the sky, a long wall) would fill whole rows of cells; they
// are kept in a short list of their own that every trace tries.
namespace Abomination::World
{
    class BrushGrid
    {
    public:
        // 8 m: a few brushes of the ground and of one house per cell. Smaller cells hold fewer brushes but a long trace
        // (a shot across the town) crosses more of them.
        static constexpr double DefaultCellSize = 8.0;

        // A brush wider or deeper than this many cells goes to the list of large brushes.
        static constexpr int LargeBrushCells = 16;

        BrushGrid() = default;

        // Lays the cells over the bounding boxes of all brushes and sorts every brush into the cells it reaches.
        // The grid keeps only indices into brushes, so it stays valid while the same list of brushes (unchanged) is
        // traced, even if the list moves to another place in memory.
        explicit BrushGrid(std::span<const CollisionBrush> brushes, double cellSize = DefaultCellSize);

        // Puts into found (emptied first) every brush (its index in the list the grid was built from) that a box of
        // halfExtents moving from start to end may touch: the large brushes, then those in the cells of the way, every
        // index once, smallest first. The way is widened by margin on every side (see TraceBox: SurfaceEpsilon). Safe to
        // call from several threads at once, each with its own found.
        void GatherBrushesNearWay(const glm::dvec3& start, const glm::dvec3& end, const glm::dvec3& halfExtents,
                                  double margin, std::vector<std::uint32_t>& found) const;

        [[nodiscard]] std::size_t GetBrushCount() const noexcept;

    private:
        double m_cellSize = DefaultCellSize;
        double m_originX = 0.0, m_originZ = 0.0;      // the corner of cell (0, 0): the smallest X and Z of all brushes
        int m_columns = 0, m_rows = 0;               // cells along X and along Z
        std::size_t m_brushCount = 0;

        // The brushes of every cell, one after another: those of cell c are m_cellBrushes[m_cellStarts[c]] up to
        // m_cellBrushes[m_cellStarts[c + 1]] (the layout of a sparse matrix, CSR: two arrays instead of a vector per
        // cell, so the grid is a few allocations, not thousands).
        std::vector<std::uint32_t> m_cellStarts;
        std::vector<std::uint32_t> m_cellBrushes;

        std::vector<std::uint32_t> m_largeBrushes;
    };

    // The brushes of the level as traces get them: the list, and the grid that finds the ones near a way (nullptr: every
    // brush is tried, as a list of a few brushes in a test or the boxes of the characters). Made from a list alone where
    // a list was enough before.
    struct BrushSet
    {
        std::span<const CollisionBrush> brushes;
        const BrushGrid* grid = nullptr;

        // Only these brushes (indices into brushes, smallest first) are tried, and not the grid: for many traces in one
        // small place (see GatherBrushesInBox). nullptr: all of them.
        const std::vector<std::uint32_t>* nearBrushes = nullptr;

        BrushSet() = default;

        BrushSet(std::span<const CollisionBrush> list, const BrushGrid* brushGrid = nullptr)
            : brushes(list)
            , grid(brushGrid)
        {}

        BrushSet(const std::vector<CollisionBrush>& list)
            : brushes(list)
        {}
    };

    // Puts into found (emptied first) every brush of the set whose bounding box reaches into box (its index, smallest
    // first). A trace that stays inside box, the size of what moves included, hits the same with these alone.
    void GatherBrushesInBox(const BrushSet& set, const Core::BoundingBox& box, std::vector<std::uint32_t>& found);
}
