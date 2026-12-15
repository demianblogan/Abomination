#include "World/MeshSquares.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>

namespace Abomination::World
{
    std::vector<MeshSquare> SplitMeshIntoSquares(const Renderer::MeshData& mesh, float squareSize)
    {
        std::vector<MeshSquare> result;
        if (mesh.indices.empty())
            return result;

        // The triangles of every square (the index of the first of their three indices), by the column and the row of
        // the square. A std::map keeps the squares in the same order in every run.
        std::map<std::pair<int, int>, std::vector<std::size_t>> squares;
        for (std::size_t first = 0; first + 2 < mesh.indices.size(); first += 3)
        {
            const glm::vec3 middle = (mesh.vertices[mesh.indices[first]].position +
                                      mesh.vertices[mesh.indices[first + 1]].position +
                                      mesh.vertices[mesh.indices[first + 2]].position) / 3.0f;
            const std::pair<int, int> square(static_cast<int>(std::floor(middle.x / squareSize)),
                                             static_cast<int>(std::floor(middle.z / squareSize)));
            squares[square].push_back(first);
        }

        // Every square copies the vertices its triangles use, once each: newIndex[old vertex] is its place in the square,
        // or NotCopied. The marks are reset after each square, so the array is made only once.
        constexpr std::uint32_t NotCopied = std::numeric_limits<std::uint32_t>::max();
        std::vector<std::uint32_t> newIndex(mesh.vertices.size(), NotCopied);
        const bool hasSkin = !mesh.skin.empty();
        result.reserve(squares.size());
        for (const auto& [square, triangles] : squares)
        {
            MeshSquare part;
            part.mesh.indices.reserve(triangles.size() * 3);
            for (const std::size_t first : triangles)
                for (std::size_t corner = 0; corner < 3; ++corner)
                {
                    const std::uint32_t old = mesh.indices[first + corner];
                    if (newIndex[old] == NotCopied)
                    {
                        newIndex[old] = static_cast<std::uint32_t>(part.mesh.vertices.size());
                        part.mesh.vertices.push_back(mesh.vertices[old]);
                        if (hasSkin)
                            part.mesh.skin.push_back(mesh.skin[old]);
                    }
                    part.mesh.indices.push_back(newIndex[old]);
                }
            for (const std::size_t first : triangles)
                for (std::size_t corner = 0; corner < 3; ++corner)
                    newIndex[mesh.indices[first + corner]] = NotCopied;

            // The sphere around the box of the vertices: a triangle may reach out of its square, the box keeps all of it.
            glm::vec3 minimum(std::numeric_limits<float>::max());
            glm::vec3 maximum(std::numeric_limits<float>::lowest());
            for (const Renderer::MeshVertex& vertex : part.mesh.vertices)
            {
                minimum = glm::min(minimum, vertex.position);
                maximum = glm::max(maximum, vertex.position);
            }
            part.center = (minimum + maximum) / 2.0f;
            part.radius = glm::length(maximum - minimum) / 2.0f;
            result.push_back(std::move(part));
        }
        return result;
    }
}
