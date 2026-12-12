#include "World/LevelMesh.h"
#include "World/MapParser.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <string_view>

namespace Abomination::World
{
    namespace
    {
        constexpr float Tolerance = 1e-5f;

        // A cube of 64 units (2 meters) with one corner at the map origin, and a player start.
        constexpr std::string_view CubeMap = R"({
"classname" "worldspawn"
{
( 0 0 64 ) ( 0 0 0 ) ( 0 64 0 ) Crate [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 64 64 0 ) ( 64 0 0 ) ( 64 0 64 ) Crate [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 64 0 0 ) ( 0 0 0 ) ( 0 0 64 ) Crate [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 0 64 64 ) ( 0 64 0 ) ( 64 64 0 ) Crate [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 0 64 0 ) ( 0 0 0 ) ( 64 0 0 ) Crate [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
( 64 0 64 ) ( 0 0 64 ) ( 0 64 64 ) Crate [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
}
}
)";

        LevelMesh BuildFromMap(std::string_view mapText)
        {
            const std::expected<MapData, std::string> map = ParseMap(mapText);
            EXPECT_TRUE(map.has_value()) << (map.has_value() ? "" : map.error());

            // Every texture is 64 x 64 texels.
            return BuildLevelMesh(map.value().entities.at(0), [](const std::string&) { return glm::ivec2(64, 64); });
        }

        // The cube map has one texture on all faces, so its level mesh has exactly one part.
        const Renderer::MeshData& GetOnlyPart(const LevelMesh& mesh)
        {
            EXPECT_EQ(mesh.parts.size(), 1u);

            return mesh.parts.at(0).data;
        }
    }

    TEST(LevelMesh, CubeGivesTwoTrianglesPerFace)
    {
        const LevelMesh mesh = BuildFromMap(CubeMap);
        const Renderer::MeshData& data = GetOnlyPart(mesh);

        EXPECT_EQ(mesh.statistics.brushCount, 1);
        EXPECT_EQ(mesh.statistics.faceCount, 6);
        EXPECT_EQ(mesh.statistics.triangleCount, 12);
        EXPECT_EQ(data.vertices.size(), 24u);
        EXPECT_EQ(data.indices.size(), 36u);
    }

    TEST(LevelMesh, VerticesAreInGameMetersAndAxes)
    {
        const LevelMesh mesh = BuildFromMap(CubeMap);
        const Renderer::MeshData& data = GetOnlyPart(mesh);
        ASSERT_FALSE(data.vertices.empty());

        // Map x and y from 0 to 64 and z from 0 to 64 become game x from 0 to 2, y from 0 to 2 and z from -2 to 0.
        for (const Renderer::MeshVertex& vertex : data.vertices)
        {
            EXPECT_TRUE(std::abs(vertex.position.x) < Tolerance || std::abs(vertex.position.x - 2.0f) < Tolerance);
            EXPECT_TRUE(std::abs(vertex.position.y) < Tolerance || std::abs(vertex.position.y - 2.0f) < Tolerance);
            EXPECT_TRUE(std::abs(vertex.position.z) < Tolerance || std::abs(vertex.position.z + 2.0f) < Tolerance);
        }
    }

    TEST(LevelMesh, NormalsPointOutOfCube)
    {
        const LevelMesh mesh = BuildFromMap(CubeMap);
        const Renderer::MeshData& data = GetOnlyPart(mesh);
        ASSERT_FALSE(data.vertices.empty());
        const glm::vec3 cubeCenter(1.0f, 1.0f, -1.0f);

        for (const Renderer::MeshVertex& vertex : data.vertices)
        {
            EXPECT_NEAR(glm::length(vertex.normal), 1.0f, Tolerance);
            EXPECT_GT(glm::dot(vertex.normal, vertex.position - cubeCenter), 0.0f);
        }
    }

    TEST(LevelMesh, TrianglesGoCounterClockwiseSeenFromOutside)
    {
        // The front side of every triangle (counter-clockwise order) must face the same way as the normal of its face.
        const LevelMesh mesh = BuildFromMap(CubeMap);
        const Renderer::MeshData& data = GetOnlyPart(mesh);
        ASSERT_FALSE(data.indices.empty());

        for (std::size_t first = 0; first < data.indices.size(); first += 3)
        {
            const Renderer::MeshVertex& a = data.vertices[data.indices[first]];
            const Renderer::MeshVertex& b = data.vertices[data.indices[first + 1]];
            const Renderer::MeshVertex& c = data.vertices[data.indices[first + 2]];

            const glm::vec3 triangleFacing = glm::cross(b.position - a.position, c.position - a.position);
            EXPECT_GT(glm::dot(triangleFacing, a.normal), 0.0f);
        }
    }

    TEST(LevelMesh, EveryFaceOfCubeShowsTextureOnce)
    {
        // Every face of the cube is 64 x 64 units with texture axes along its edges, so with a 64 x 64 texture its
        // corners get texture coordinates 0 and 1: the texture fits the face exactly once.
        const LevelMesh mesh = BuildFromMap(CubeMap);
        const Renderer::MeshData& data = GetOnlyPart(mesh);
        ASSERT_FALSE(data.vertices.empty());

        bool hasZero = false;
        bool hasOne = false;
        for (const Renderer::MeshVertex& vertex : data.vertices)
            for (const float coordinate : {vertex.texCoord.x, vertex.texCoord.y})
            {
                const bool isZero = std::abs(coordinate) < Tolerance;
                const bool isOne = std::abs(coordinate - 1.0f) < Tolerance;
                EXPECT_TRUE(isZero || isOne) << coordinate;
                hasZero = hasZero || isZero;
                hasOne = hasOne || isOne;
            }

        EXPECT_TRUE(hasZero);
        EXPECT_TRUE(hasOne);
    }

    TEST(LevelMesh, TextureSizeIsAskedByTextureName)
    {
        const std::expected<MapData, std::string> map = ParseMap(CubeMap);
        ASSERT_TRUE(map.has_value());

        std::vector<std::string> askedNames;
        const LevelMesh mesh = BuildLevelMesh(map.value().entities.at(0), [&askedNames](const std::string& name)
        {
            askedNames.push_back(name);
            return glm::ivec2(64, 64);
        });

        ASSERT_EQ(askedNames.size(), 6u); // once per face
        for (const std::string& name : askedNames)
            EXPECT_EQ(name, "Crate");
    }

    TEST(LevelMesh, FacesAreSplitByTexture)
    {
        // The cube with two textures: the bottom face is Floor, the other five are Wall.
        std::string mapText(CubeMap);
        const std::size_t bottomFace = mapText.find("( 0 64 0 ) ( 0 0 0 ) ( 64 0 0 ) Crate");
        ASSERT_NE(bottomFace, std::string::npos);
        mapText.replace(mapText.find("Crate", bottomFace), 5, "Floor");
        for (std::size_t position = mapText.find("Crate"); position != std::string::npos; position = mapText.find("Crate"))
            mapText.replace(position, 5, "Wall");

        const LevelMesh mesh = BuildFromMap(mapText);

        // Parts come in the order the textures first appear: four Wall faces come before the bottom face in the file.
        ASSERT_EQ(mesh.parts.size(), 2u);
        EXPECT_EQ(mesh.parts[0].textureName, "Wall");
        EXPECT_EQ(mesh.parts[0].data.indices.size(), 5u * 6u); // 5 faces, 2 triangles each
        EXPECT_EQ(mesh.parts[1].textureName, "Floor");
        EXPECT_EQ(mesh.parts[1].data.indices.size(), 6u);

        // Every part is a mesh of its own: its indices point only to its own vertices.
        for (const LevelMeshPart& part : mesh.parts)
            for (const std::uint32_t index : part.data.indices)
                EXPECT_LT(index, part.data.vertices.size());

        EXPECT_EQ(mesh.statistics.faceCount, 6);
        EXPECT_EQ(mesh.statistics.triangleCount, 12);
    }

    TEST(LevelMesh, NoDrawFacesAreNeitherDrawnNorLit)
    {
        // The cube with only its top drawn: the other five faces are nodraw, as the walls and bottom of the ground.
        std::string mapText(CubeMap);
        const std::size_t topFace = mapText.find("( 64 0 64 ) ( 0 0 64 ) ( 0 64 64 ) Crate");
        ASSERT_NE(topFace, std::string::npos);
        mapText.replace(mapText.find("Crate", topFace), 5, "Floor");
        for (std::size_t position = mapText.find("Crate"); position != std::string::npos; position = mapText.find("Crate"))
            mapText.replace(position, 5, std::string(NoDrawTextureName));

        const LevelMesh mesh = BuildFromMap(mapText);
        ASSERT_EQ(mesh.parts.size(), 1u);
        EXPECT_EQ(mesh.parts[0].textureName, "Floor");
        EXPECT_EQ(mesh.parts[0].data.indices.size(), 6u);
        EXPECT_EQ(mesh.lightmap.faces.size(), 1u);
        EXPECT_EQ(mesh.statistics.faceCount, 1);
    }

    TEST(LevelMesh, VerticesCarryTheFiresOfTheirFace)
    {
        // A fire 1 m above the middle of the top of the cube (game y 3: the cube is 2 m tall): it reaches the top, the
        // other faces turn their backs to it or have it beside their plane.
        const std::expected<MapData, std::string> map = ParseMap(CubeMap);
        ASSERT_TRUE(map.has_value());
        const std::vector<FireSource> fires = {FireSource{.position = {1.0f, 3.0f, -1.0f}}};
        const LevelMesh mesh =
            BuildLevelMesh(map.value().entities.at(0), [](const std::string&) { return glm::ivec2(64, 64); }, fires);

        // The 4 corners of the top carry fire 0; every other vertex none.
        int withFire = 0;
        for (const Renderer::MeshVertex& vertex : GetOnlyPart(mesh).vertices)
        {
            EXPECT_EQ(vertex.fires[1], Renderer::NoFireIndex);
            if (vertex.fires[0] == 0)
            {
                ++withFire;
                EXPECT_NEAR(vertex.position.y, 2.0f, Tolerance);
            }
            else
                EXPECT_EQ(vertex.fires[0], Renderer::NoFireIndex);
        }
        EXPECT_EQ(withFire, 4);
    }
}
