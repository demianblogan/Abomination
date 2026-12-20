#include "Renderer/Assets/MeshStore.h"

#include "Core/Logging/Log.h"
#include "Renderer/Assets/MeshPrimitives.h"

#include <cassert>

namespace Abomination::Renderer
{
    using Core::LogCategory;
    using Core::LogLevel;

    MeshStore::MeshStore()
        : m_fallbackMesh(Mesh::Create(CreateCubeMeshData()))
    {}

    MeshHandle MeshStore::Add(const std::string& name, const MeshData& data, Core::AssetLifetime lifetime)
    {
        // An empty buffer cannot be created in OpenGL (glNamedBufferStorage needs a size above 0), and there would be
        // nothing to draw anyway.
        if (data.vertices.empty() || data.indices.size() < 3)
        {
            Core::Log::Write(LogCategory::Renderer, LogLevel::Warning, "Mesh {} has no triangles, replaced by the fallback",
                             name);

            return m_cache.Add(name, Mesh::Create(CreateCubeMeshData()), lifetime);
        }

        Core::Log::Write(LogCategory::Renderer, LogLevel::Debug, "Mesh added: {} ({} vertices, {} indices)", name,
                         data.vertices.size(), data.indices.size());

        return m_cache.Add(name, Mesh::Create(data), lifetime);
    }

    std::vector<MeshHandle> MeshStore::AddBatch(std::span<const std::string> names, std::span<const MeshData* const> parts,
                                                Core::AssetLifetime lifetime)
    {
        assert(names.size() == parts.size());

        // The parts that can be drawn go into the batch; the others become the fallback cube through Add.
        std::vector<const MeshData*> drawable;
        for (const MeshData* part : parts)
            if (!part->vertices.empty() && part->indices.size() >= 3)
                drawable.push_back(part);
        std::vector<Mesh> meshes = drawable.empty() ? std::vector<Mesh>() : Mesh::CreateBatch(drawable);
        Core::Log::Write(LogCategory::Renderer, LogLevel::Debug, "Meshes added in one batch: {} of {}", meshes.size(),
                         parts.size());

        std::vector<MeshHandle> handles;
        handles.reserve(parts.size());
        std::size_t next = 0;
        for (std::size_t index = 0; index < parts.size(); ++index)
        {
            const MeshData& part = *parts[index];
            if (part.vertices.empty() || part.indices.size() < 3)
                handles.push_back(Add(names[index], part, lifetime));
            else
                handles.push_back(m_cache.Add(names[index], std::move(meshes[next++]), lifetime));
        }
        return handles;
    }

    void MeshStore::ExtendLifetime(MeshHandle handle, Core::AssetLifetime lifetime)
    {
        m_cache.ExtendLifetime(handle, lifetime);
    }

    void MeshStore::RemoveAll(Core::AssetLifetime lifetime)
    {
        // The returned names are not needed: unlike the texture store, this one remembers nothing else about its meshes.
        m_cache.RemoveAll(lifetime);
    }

    const Mesh& MeshStore::Get(MeshHandle handle) const
    {
        const Mesh* mesh = m_cache.Get(handle);
        if (mesh == nullptr)
            return m_fallbackMesh;

        return *mesh;
    }

    std::size_t MeshStore::GetCount() const noexcept
    {
        return m_cache.GetCount();
    }

    const std::string* MeshStore::GetName(MeshHandle handle) const
    {
        return m_cache.GetPath(handle);
    }
}
