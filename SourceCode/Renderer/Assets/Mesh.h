#pragma once

#include "Renderer/Assets/MeshData.h"
#include "Renderer/OpenGL/GLBuffer.h"
#include "Renderer/OpenGL/GLVertexArray.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace Abomination::Renderer
{
    // Geometry in video memory, ready to be drawn: the vertex buffer, the index buffer and the vertex array that tells
    // OpenGL how to read them (the layout of MeshVertex). Many objects can draw the same mesh: 50 crates are 50 draws of
    // one mesh, the geometry is stored once. Kept in MeshStore and referred to by MeshHandle. Move-only.
    //
    // Every shader that draws meshes reads the position at layout(location = 0), the texture coordinates at
    // layout(location = 1) and the normal at layout(location = 2) (a shader may leave out what it does not need); a skinned
    // mesh adds the joints and weights of its vertices at 3 and 4, from a second buffer (see ShaderInterface.h).
    //
    // Several meshes can share their buffers (see CreateBatch): the squares of a level, each still drawn by itself, or all
    // that are in view at once, in one call (see GetBatch and GetDrawRange).
    class Mesh
    {
    public:
        // The buffers in video memory: the vertex buffer, the index buffer, the skin of every vertex (VertexSkin, for a
        // skinned mesh only) and the vertex array that reads them. The vertex array only refers to the buffers, so it is
        // declared after them and destroyed before them. Shared by the meshes of a batch.
        struct Geometry
        {
            GLBuffer vertexBuffer;
            GLBuffer indexBuffer;
            std::optional<GLBuffer> skinBuffer;
            GLVertexArray vertexArray;
        };

        // Where the triangles of a mesh are in its geometry: count indices from the index firstIndex, each index added to
        // baseVertex (the first vertex of the mesh in the shared vertex buffer). The arguments of glDrawElementsBaseVertex.
        struct DrawRange
        {
            std::uint32_t firstIndex = 0;
            std::uint32_t indexCount = 0;
            std::int32_t baseVertex = 0;
        };

        // Uploads the vertices and indices to the GPU. data must have at least one triangle.
        [[nodiscard]] static Mesh Create(const MeshData& data);

        // Uploads the vertices and indices of all parts into one vertex buffer and one index buffer, and returns a mesh
        // for every part, in their order. Every part must have at least one triangle, and none a skin.
        [[nodiscard]] static std::vector<Mesh> CreateBatch(std::span<const MeshData* const> parts);

        Mesh(const Mesh&) = delete;
        Mesh& operator=(const Mesh&) = delete;
        Mesh(Mesh&&) noexcept = default;
        Mesh& operator=(Mesh&&) noexcept = default;
        ~Mesh() = default;

        // Draws all triangles of the mesh with the shader program and textures that are currently bound.
        void Draw() const;

        [[nodiscard]] std::size_t GetVertexCount() const noexcept;
        [[nodiscard]] std::size_t GetIndexCount() const noexcept;

        // The mesh has a skin (see VertexSkin): it is drawn bent by the joint matrices of its skeleton.
        [[nodiscard]] bool IsSkinned() const noexcept;

        // Bytes of video memory taken by the vertices and indices of this mesh (its share of a batch).
        [[nodiscard]] std::size_t GetVideoMemorySize() const noexcept;

        // The geometry the mesh is drawn from: the same for all meshes of a batch, so those can be drawn together (bind
        // its vertex array, then one glMultiDrawElementsBaseVertex with the ranges of the meshes). A mesh of its own has a
        // geometry of its own.
        [[nodiscard]] const Geometry& GetGeometry() const noexcept { return *m_geometry; }
        [[nodiscard]] DrawRange GetDrawRange() const noexcept { return m_range; }

    private:
        Mesh(std::shared_ptr<const Geometry> geometry, std::size_t vertexCount, DrawRange range) noexcept;

        std::shared_ptr<const Geometry> m_geometry;
        std::size_t m_vertexCount = 0;
        DrawRange m_range;
    };
}
