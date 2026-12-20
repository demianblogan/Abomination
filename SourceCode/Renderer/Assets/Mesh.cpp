#include "Renderer/Assets/Mesh.h"

#include "Renderer/OpenGL/GLCommandCounts.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>

#include <algorithm>
#include <cassert>
#include <span>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The vertices are read from binding slot 0; the skin of a skinned mesh from slot 1.
        constexpr std::uint32_t VertexBufferBinding = 0;
        constexpr std::uint32_t SkinBufferBinding = 1;
    }

    namespace
    {
        // Uploads vertices, indices and (for a skinned mesh) the skin to the GPU once, and describes how the vertex
        // array reads them: from now on they live in video memory.
        std::shared_ptr<const Mesh::Geometry> UploadGeometry(std::span<const MeshVertex> vertices,
                                                             std::span<const std::uint32_t> indices,
                                                             std::span<const VertexSkin> skin)
        {
            GLBuffer vertexBuffer(std::as_bytes(vertices));
            GLBuffer indexBuffer(std::as_bytes(indices));

            // Describe the layout of MeshVertex and connect both buffers.
            GLVertexArray vertexArray;
            vertexArray.SetVertexBuffer(VertexBufferBinding, vertexBuffer, sizeof(MeshVertex));
            vertexArray.SetFloatAttribute(MeshPositionAttribute, VertexBufferBinding, 3, offsetof(MeshVertex, position));
            vertexArray.SetFloatAttribute(MeshTexCoordAttribute, VertexBufferBinding, 2, offsetof(MeshVertex, texCoord));
            vertexArray.SetFloatAttribute(MeshNormalAttribute, VertexBufferBinding, 3, offsetof(MeshVertex, normal));
            vertexArray.SetFloatAttribute(MeshTangentAttribute, VertexBufferBinding, 4, offsetof(MeshVertex, tangent));
            vertexArray.SetFloatAttribute(MeshLightmapTexCoordAttribute, VertexBufferBinding, 2,
                                          offsetof(MeshVertex, lightmapTexCoord));
            // The numbers of the fires are read as 0..1 (byte / 255) and turned back into whole numbers by the shader:
            // read as integers straight away (glVertexArrayAttribIFormat with bytes), the Intel driver gave the shader
            // wrong numbers.
            vertexArray.SetNormalizedByteAttribute(MeshFiresAttribute, VertexBufferBinding, 4, offsetof(MeshVertex, fires));
            vertexArray.SetIndexBuffer(indexBuffer);

            // A skinned mesh: the joints and weights of every vertex in a second buffer, so a rigid mesh does not carry
            // them.
            std::optional<GLBuffer> skinBuffer;
            if (!skin.empty())
            {
                assert(skin.size() == vertices.size());
                skinBuffer.emplace(std::as_bytes(skin));
                vertexArray.SetVertexBuffer(SkinBufferBinding, *skinBuffer, sizeof(VertexSkin));
                vertexArray.SetUnsignedIntAttribute(MeshJointsAttribute, SkinBufferBinding, 4, offsetof(VertexSkin, joints));
                vertexArray.SetFloatAttribute(MeshWeightsAttribute, SkinBufferBinding, 4, offsetof(VertexSkin, weights));
            }

            return std::make_shared<const Mesh::Geometry>(Mesh::Geometry{
                .vertexBuffer = std::move(vertexBuffer),
                .indexBuffer = std::move(indexBuffer),
                .skinBuffer = std::move(skinBuffer),
                .vertexArray = std::move(vertexArray),
            });
        }

        // At least one triangle, and only whole triangles: every 3 indices are one. MeshStore replaces empty data with the
        // fallback cube before it gets here. Draw() promises the driver that every index names one of the vertices of
        // the mesh (see glDrawRangeElementsBaseVertex there).
        [[maybe_unused]] bool IsDrawable(const MeshData& data)
        {
            return !data.vertices.empty() && data.indices.size() >= 3 && data.indices.size() % 3 == 0 &&
                   std::ranges::all_of(data.indices, [&](std::uint32_t index) { return index < data.vertices.size(); });
        }
    }

    Mesh Mesh::Create(const MeshData& data)
    {
        assert(IsDrawable(data));
        return Mesh(UploadGeometry(data.vertices, data.indices, data.skin), data.vertices.size(),
                    {.firstIndex = 0, .indexCount = static_cast<std::uint32_t>(data.indices.size()), .baseVertex = 0});
    }

    std::vector<Mesh> Mesh::CreateBatch(std::span<const MeshData* const> parts)
    {
        // The parts one after another: the vertices of a part start at its base vertex, its indices at its first index.
        // The indices stay as they are (from 0 within the part): the base vertex is added to them when it is drawn.
        std::vector<MeshVertex> vertices;
        std::vector<std::uint32_t> indices;
        std::vector<DrawRange> ranges;
        ranges.reserve(parts.size());
        for (const MeshData* part : parts)
        {
            assert(IsDrawable(*part) && part->skin.empty());
            ranges.push_back({.firstIndex = static_cast<std::uint32_t>(indices.size()),
                              .indexCount = static_cast<std::uint32_t>(part->indices.size()),
                              .baseVertex = static_cast<std::int32_t>(vertices.size())});
            vertices.insert(vertices.end(), part->vertices.begin(), part->vertices.end());
            indices.insert(indices.end(), part->indices.begin(), part->indices.end());
        }

        const std::shared_ptr<const Geometry> geometry = UploadGeometry(vertices, indices, {});
        std::vector<Mesh> meshes;
        meshes.reserve(parts.size());
        for (std::size_t index = 0; index < parts.size(); ++index)
            meshes.push_back(Mesh(geometry, parts[index]->vertices.size(), ranges[index]));
        return meshes;
    }

    Mesh::Mesh(std::shared_ptr<const Geometry> geometry, std::size_t vertexCount, DrawRange range) noexcept
        : m_geometry(std::move(geometry))
        , m_vertexCount(vertexCount)
        , m_range(range)
    {}

    void Mesh::Draw() const
    {
        CountDraw();
        // glDrawRangeElementsBaseVertex takes indexCount indices from the index buffer of the bound vertex array, starting
        // at firstIndex (the last argument but one is the offset into the index buffer in bytes), adds baseVertex to
        // each and draws a triangle for every 3 of them.
        //
        // The range is a promise: every index (before baseVertex is added) is between 0 and the vertex count - 1. Without
        // that promise the Intel driver reads the whole index buffer on the CPU at every draw to find the smallest and
        // largest index: measured in the benchmark (Tools/Profiling), a dog of 3850 triangles cost 0.3 ms of CPU per draw,
        // and the frame went from 5.3 ms (190 FPS) to 2.5 ms (400 FPS) with the range given.
        m_geometry->vertexArray.Bind();
        glDrawRangeElementsBaseVertex(GL_TRIANGLES, 0, static_cast<GLuint>(m_vertexCount - 1),
                                      static_cast<GLsizei>(m_range.indexCount), GL_UNSIGNED_INT,
                                      reinterpret_cast<const void*>(std::uintptr_t{m_range.firstIndex} * sizeof(GLuint)),
                                      m_range.baseVertex);
    }

    std::size_t Mesh::GetVertexCount() const noexcept
    {
        return m_vertexCount;
    }

    std::size_t Mesh::GetIndexCount() const noexcept
    {
        return m_range.indexCount;
    }

    bool Mesh::IsSkinned() const noexcept
    {
        return m_geometry->skinBuffer.has_value();
    }

    std::size_t Mesh::GetVideoMemorySize() const noexcept
    {
        const std::size_t skinSize = IsSkinned() ? m_vertexCount * sizeof(VertexSkin) : 0;
        return m_vertexCount * sizeof(MeshVertex) + m_range.indexCount * sizeof(std::uint32_t) + skinSize;
    }
}
