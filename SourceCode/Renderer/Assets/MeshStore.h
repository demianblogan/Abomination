#pragma once

#include "Core/Assets/AssetCache.h"
#include "Core/Assets/AssetHandle.h"
#include "Core/Assets/AssetLifetime.h"
#include "Renderer/Assets/Mesh.h"
#include "Renderer/Assets/MeshData.h"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace Abomination::Renderer
{
    using MeshHandle = Core::AssetHandle<Mesh>;

    // Keeps every mesh exactly once and hands out handles to them. Meshes are added from geometry built in memory and
    // named like asset paths: the parts of a level ("Maps/Test.map#Episode1/Wall_MossyBrick"), shapes of MeshPrimitives
    // ("Primitives/Cube"), the parts of models ("Models/Weapons/Shotgun.glb#Pump_low_Shotgun_0", see ModelStore).
    //
    // Get() of an invalid handle gives a fallback cube, so drawing code never has to check for nullptr: with the
    // fallback texture on it, a broken mesh reference shows up as a magenta and black cube.
    //
    // Requires a current OpenGL context. Move-only.
    class MeshStore
    {
    public:
        MeshStore();

        // Stores a mesh made of data under name for the lifetime and returns its handle. The same name again replaces the
        // mesh and keeps the handle. Empty data (no triangles) cannot be drawn: the fallback cube is stored instead, with
        // a warning.
        MeshHandle Add(const std::string& name, const MeshData& data, Core::AssetLifetime lifetime);

        // Stores the parts as meshes that share one vertex buffer and one index buffer (see Mesh::CreateBatch), under
        // their names (as many as parts), and returns their handles in the same order. The parts that have no triangles are
        // stored as the fallback cube, each with a buffer of its own.
        std::vector<MeshHandle> AddBatch(std::span<const std::string> names, std::span<const MeshData* const> parts,
                                         Core::AssetLifetime lifetime);

        // Moves the mesh to the longer of its lifetime and the given one (see AssetCache::ExtendLifetime).
        void ExtendLifetime(MeshHandle handle, Core::AssetLifetime lifetime);

        // Removes every mesh of the lifetime group from video memory; their handles become invalid.
        void RemoveAll(Core::AssetLifetime lifetime);

        // The mesh of the handle. An invalid handle gives the fallback cube.
        [[nodiscard]] const Mesh& Get(MeshHandle handle) const;


        // The name the mesh was added with, or nullptr for an invalid handle. For the entity inspector.
        [[nodiscard]] const std::string* GetName(MeshHandle handle) const;

        [[nodiscard]] std::size_t GetCount() const noexcept;

    private:
        Core::AssetCache<Mesh> m_cache;

        // Returned by Get() for invalid handles.
        Mesh m_fallbackMesh;
    };
}
