#include "World/BrushGrid.h"

#include "Core/Profiling/ProfileZone.h"

#include <glm/common.hpp>
#include <glm/vector_relational.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace Abomination::World
{
    namespace
    {
        // The range of cells [first, last] that the span [minimum, maximum] (along one axis) reaches, clamped to the grid.
        // first > last when it misses the grid.
        struct CellRange
        {
            int first = 0;
            int last = -1;
        };

        CellRange FindCells(double minimum, double maximum, double origin, double cellSize, int count)
        {
            const double first = std::floor((minimum - origin) / cellSize);
            const double last = std::floor((maximum - origin) / cellSize);
            return {static_cast<int>(std::max(first, 0.0)),
                    static_cast<int>(std::min(last, static_cast<double>(count - 1)))};
        }
    }

    BrushGrid::BrushGrid(std::span<const CollisionBrush> brushes, double cellSize)
        : m_cellSize(cellSize)
        , m_brushCount(brushes.size())
    {
        PROFILE_ZONE();
        if (brushes.empty())
            return;

        // The grid covers the boxes of all brushes on the ground plane (X and Z).
        double minimumX = std::numeric_limits<double>::max(), minimumZ = minimumX;
        double maximumX = std::numeric_limits<double>::lowest(), maximumZ = maximumX;
        for (const CollisionBrush& brush : brushes)
        {
            minimumX = std::min(minimumX, brush.bounds.minimum.x);
            minimumZ = std::min(minimumZ, brush.bounds.minimum.z);
            maximumX = std::max(maximumX, brush.bounds.maximum.x);
            maximumZ = std::max(maximumZ, brush.bounds.maximum.z);
        }
        m_originX = minimumX;
        m_originZ = minimumZ;
        m_columns = static_cast<int>(std::floor((maximumX - minimumX) / cellSize)) + 1;
        m_rows = static_cast<int>(std::floor((maximumZ - minimumZ) / cellSize)) + 1;

        // Two passes over the brushes: first count the brushes of every cell, so every cell knows where its part of
        // m_cellBrushes starts; then write the indices there.
        const auto cellsOf = [&](const CollisionBrush& brush)
        {
            return std::pair{FindCells(brush.bounds.minimum.x, brush.bounds.maximum.x, m_originX, cellSize, m_columns),
                             FindCells(brush.bounds.minimum.z, brush.bounds.maximum.z, m_originZ, cellSize, m_rows)};
        };
        const auto isLarge = [](const CellRange& columns, const CellRange& rows)
        {
            return columns.last - columns.first + 1 > LargeBrushCells || rows.last - rows.first + 1 > LargeBrushCells;
        };

        const std::size_t cellCount = static_cast<std::size_t>(m_columns) * static_cast<std::size_t>(m_rows);
        m_cellStarts.assign(cellCount + 1, 0);
        for (const CollisionBrush& brush : brushes)
        {
            const auto [columns, rows] = cellsOf(brush);
            if (isLarge(columns, rows))
                continue;
            for (int row = rows.first; row <= rows.last; ++row)
                for (int column = columns.first; column <= columns.last; ++column)
                    ++m_cellStarts[static_cast<std::size_t>(row) * m_columns + column + 1];
        }
        // The counts become starts: every cell starts where the cells before it end (a running sum).
        for (std::size_t cell = 0; cell < cellCount; ++cell)
            m_cellStarts[cell + 1] += m_cellStarts[cell];

        m_cellBrushes.resize(m_cellStarts.back());
        std::vector<std::uint32_t> written(cellCount, 0);
        for (std::size_t index = 0; index < brushes.size(); ++index)
        {
            const auto [columns, rows] = cellsOf(brushes[index]);
            if (isLarge(columns, rows))
            {
                m_largeBrushes.push_back(static_cast<std::uint32_t>(index));
                continue;
            }
            for (int row = rows.first; row <= rows.last; ++row)
                for (int column = columns.first; column <= columns.last; ++column)
                {
                    const std::size_t cell = static_cast<std::size_t>(row) * m_columns + column;
                    m_cellBrushes[m_cellStarts[cell] + written[cell]++] = static_cast<std::uint32_t>(index);
                }
        }
    }

    void BrushGrid::GatherBrushesNearWay(const glm::dvec3& start, const glm::dvec3& end, const glm::dvec3& halfExtents,
                                         double margin, std::vector<std::uint32_t>& found) const
    {
        found.assign(m_largeBrushes.begin(), m_largeBrushes.end());
        if (m_columns == 0)
            return;

        // How far around the line of its center the moving box reaches, along X and along Z.
        const double reachX = halfExtents.x + margin, reachZ = halfExtents.z + margin;

        // Row by row (strips of cells along X), the part of the way inside the strip, widened by the reach:
        //
        //    strip of row r:  z from rowZ0 - reachZ to rowZ1 + reachZ
        //    the center is at z(t) = start.z + t * (end.z - start.z), t from 0 to 1;
        //    it is inside the strip for t from t0 to t1, and over those t its x goes from x(t0) to x(t1);
        //    the columns from min(x(t0), x(t1)) - reachX to max(...) + reachX are the cells of the row it crosses.
        //
        // A long diagonal shot so takes a band of cells along it, not the whole rectangle around it.
        const CellRange rows = FindCells(std::min(start.z, end.z) - reachZ, std::max(start.z, end.z) + reachZ, m_originZ,
                                         m_cellSize, m_rows);
        const double deltaX = end.x - start.x, deltaZ = end.z - start.z;
        for (int row = rows.first; row <= rows.last; ++row)
        {
            const double stripZ0 = m_originZ + row * m_cellSize - reachZ;
            const double stripZ1 = m_originZ + (row + 1) * m_cellSize + reachZ;

            double t0 = 0.0, t1 = 1.0;
            if (std::abs(deltaZ) > 1e-12)
            {
                const double tA = (stripZ0 - start.z) / deltaZ, tB = (stripZ1 - start.z) / deltaZ;
                t0 = std::max(std::min(tA, tB), 0.0);
                t1 = std::min(std::max(tA, tB), 1.0);
                if (t0 > t1)
                    continue;
            }
            const double xA = start.x + deltaX * t0, xB = start.x + deltaX * t1;
            const CellRange columns =
                FindCells(std::min(xA, xB) - reachX, std::max(xA, xB) + reachX, m_originX, m_cellSize, m_columns);
            for (int column = columns.first; column <= columns.last; ++column)
            {
                const std::size_t cell = static_cast<std::size_t>(row) * m_columns + column;
                found.insert(found.end(), m_cellBrushes.begin() + m_cellStarts[cell],
                             m_cellBrushes.begin() + m_cellStarts[cell + 1]);
            }
        }

        // A brush that reaches into several cells of the way was added once for each: sorted, the copies stand next to
        // each other and are dropped. Sorted, the brushes are also tried in the order of the list, as without the grid,
        // so the same brush wins when two are hit at the same fraction.
        std::ranges::sort(found);
        found.erase(std::ranges::unique(found).begin(), found.end());
    }

    void GatherBrushesInBox(const BrushSet& set, const Core::BoundingBox& box, std::vector<std::uint32_t>& found)
    {
        const auto isOutside = [&](std::uint32_t index)
        {
            const Core::BoundingBox& bounds = set.brushes[index].bounds;
            return glm::any(glm::lessThan(bounds.maximum, box.minimum)) ||
                   glm::any(glm::greaterThan(bounds.minimum, box.maximum));
        };
        if (set.grid != nullptr)
        {
            const glm::dvec3 center = (box.minimum + box.maximum) * 0.5;
            set.grid->GatherBrushesNearWay(center, center, (box.maximum - box.minimum) * 0.5, 0.0, found);
        }
        else
        {
            found.resize(set.brushes.size());
            std::iota(found.begin(), found.end(), std::uint32_t{0});
        }
        std::erase_if(found, isOutside);
    }

    std::size_t BrushGrid::GetBrushCount() const noexcept
    {
        return m_brushCount;
    }
}
