#include "World/MeshSquares.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>

namespace Abomination::World
{
    namespace
    {
        // A flat strip along x on the ground (y = 0): count squares of 1 x 1 m, two triangles each, the vertices shared.
        Renderer::MeshData MakeStrip(int count)
        {
            Renderer::MeshData mesh;
            for (int x = 0; x <= count; ++x)
            {
                mesh.vertices.push_back(Renderer::MeshVertex{.position = glm::vec3(static_cast<float>(x), 0.0f, 0.0f)});
                mesh.vertices.push_back(Renderer::MeshVertex{.position = glm::vec3(static_cast<float>(x), 0.0f, 1.0f)});
            }
            for (std::uint32_t x = 0; x < static_cast<std::uint32_t>(count); ++x)
            {
                const std::uint32_t a = x * 2, b = a + 1, c = a + 2, d = a + 3;
                mesh.indices.insert(mesh.indices.end(), {a, b, c, c, b, d});
            }
            return mesh;
        }
    }

    // A strip 8 m long in squares of 4 m: two parts of 4 squares each, every vertex copied where its triangles went.
    TEST(MeshSquares, CutsATriangleIntoTheSquareOfItsMiddle)
    {
        const std::vector<MeshSquare> squares = SplitMeshIntoSquares(MakeStrip(8), 4.0f);
        ASSERT_EQ(squares.size(), 2u);
        for (const MeshSquare& square : squares)
        {
            EXPECT_EQ(square.mesh.indices.size(), 4u * 6u);
            EXPECT_EQ(square.mesh.vertices.size(), 10u); // 5 pairs: the edge between the halves is in both
            EXPECT_TRUE(std::ranges::all_of(square.mesh.indices,
                                            [&](std::uint32_t index) { return index < square.mesh.vertices.size(); }));
        }
    }

    TEST(MeshSquares, KeepsEveryTriangleAndItsShape)
    {
        const Renderer::MeshData strip = MakeStrip(7);
        const std::vector<MeshSquare> squares = SplitMeshIntoSquares(strip, 2.5f);
        std::size_t indexCount = 0;
        for (const MeshSquare& square : squares)
        {
            indexCount += square.mesh.indices.size();
            // Every triangle still has its two sides of 1 m along the strip and across it.
            for (std::size_t first = 0; first < square.mesh.indices.size(); first += 3)
            {
                const glm::vec3 a = square.mesh.vertices[square.mesh.indices[first]].position;
                const glm::vec3 b = square.mesh.vertices[square.mesh.indices[first + 1]].position;
                const glm::vec3 c = square.mesh.vertices[square.mesh.indices[first + 2]].position;
                EXPECT_FLOAT_EQ(glm::length(glm::cross(b - a, c - a)), 1.0f);
            }
        }
        EXPECT_EQ(indexCount, strip.indices.size());
    }

    TEST(MeshSquares, TheSphereHoldsTheSquare)
    {
        const std::vector<MeshSquare> squares = SplitMeshIntoSquares(MakeStrip(4), 4.0f);
        ASSERT_EQ(squares.size(), 1u);
        EXPECT_FLOAT_EQ(squares[0].center.x, 2.0f);
        EXPECT_FLOAT_EQ(squares[0].center.z, 0.5f);
        for (const Renderer::MeshVertex& vertex : squares[0].mesh.vertices)
            EXPECT_LE(glm::distance(vertex.position, squares[0].center), squares[0].radius + 1e-5f);
    }

    TEST(MeshSquares, NothingFromAnEmptyMesh)
    {
        EXPECT_TRUE(SplitMeshIntoSquares(Renderer::MeshData{}, 4.0f).empty());
    }
}
