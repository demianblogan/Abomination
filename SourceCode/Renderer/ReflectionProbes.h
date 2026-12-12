#pragma once

#include "Renderer/Camera/View.h"
#include "Renderer/OpenGL/GLBuffer.h"
#include "Renderer/OpenGL/GLShaderProgram.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Abomination::Renderer
{
    // A reflection probe: a point of the level from which the whole world around is seen once, into the six square faces
    // of a cube (a cube map), so a shiny surface near it reflects what it saw. Meters, in the world.
    //
    // A probe stands in a room or a street, and its box is that room: a surface reflects the world as seen from the probe,
    // not from where the surface is, so the reflection of a wall 2 m away would be in the wrong place. With the box, the
    // ray of the reflection is followed from the surface to the walls of the box, and the point where it meets them is
    // looked up from the probe instead ("box projection", or parallax correction): the reflected room stands still as
    // the player walks. A probe without a box (the open air) is looked up by the direction alone, as if the world were
    // infinitely far away, like the sky.
    struct ReflectionProbePlacement
    {
        glm::vec3 position{0.0f};
        std::optional<glm::vec3> boxMinimum;
        std::optional<glm::vec3> boxMaximum;
    };

    // The probes in the order a surface looks for its own (see ReadReflection in Lit.frag): the first whose box holds the
    // surface is taken, so the smallest boxes come first (a room inside the box of the street), the probes without a box
    // last (they hold every surface no box holds). At most ReflectionProbes::MaximumProbeCount: the rest are dropped.
    [[nodiscard]] std::vector<ReflectionProbePlacement> SortReflectionProbes(
        std::vector<ReflectionProbePlacement> placements);

    // The view of face (0..5: +X, -X, +Y, -Y, +Z, -Z, the order of OpenGL) of a cube map seen from position: looking
    // along that axis with "up" where OpenGL wants it for that face (down the -Y axis for the sides), so the picture drawn
    // with it lands in the face the right way round, and a field of view of 90 degrees, so the six faces meet edge to edge.
    [[nodiscard]] glm::mat4 CalculateCubeFaceViewMatrix(const glm::vec3& position, int face);

    // The reflection probes of a level on the GPU: one cube map of every probe, each in a few levels, sharper to blurrier
    // (see ReflectionFilter.comp), so a rough surface reads a blurred reflection and a polished one a sharp one, and the
    // places and boxes of the probes in a storage buffer for Lit.frag.
    class ReflectionProbes
    {
    public:
        // The side of a face of a cube map (pixels): the reflections on an integrated GPU are blurred anyway, and the
        // texture of 40 probes is 40 MB at this size.
        static constexpr int FaceSize = 128;

        // How many levels every cube map has (128, 64, 32, 16, 8, 4 pixels): level n holds the reflection of a surface of
        // roughness n / (LevelCount - 1), so 0 is a mirror and the last one a rough surface (see ReflectionLevelCount in
        // Lit.frag, which must match).
        static constexpr int LevelCount = 6;

        // As many as the storage buffer holds (see SortReflectionProbes).
        static constexpr int MaximumProbeCount = 64;

        // Draws the world seen through a view into the framebuffer that is bound (a face of a cube map being captured).
        using DrawWorld = std::function<void(const View& view)>;

        // Loads the filter shader and makes room for the probes (sorted, see SortReflectionProbes); nothing captured yet.
        [[nodiscard]] static std::expected<ReflectionProbes, std::string> Create(
            const std::filesystem::path& filterShaderPath, std::vector<ReflectionProbePlacement> placements);

        ReflectionProbes(const ReflectionProbes&) = delete;
        ReflectionProbes& operator=(const ReflectionProbes&) = delete;
        ReflectionProbes(ReflectionProbes&& other) noexcept;
        ReflectionProbes& operator=(ReflectionProbes&& other) noexcept;
        ~ReflectionProbes();

        // Sees the world from every probe: six faces drawn with drawWorld (the face cleared to clearColor first), then
        // blurred into the levels of its cube map. Again whenever the light of the level changes (a new lightmap).
        // Leaves the framebuffer of the screen bound and the viewport changed.
        void Capture(const DrawWorld& drawWorld, const glm::vec3& clearColor);

        // Whether anything was captured yet: without it Lit.frag reflects as before (see uniReflectionProbeCount).
        [[nodiscard]] bool IsCaptured() const noexcept { return m_isCaptured; }

        // Binds the cube maps to unit and the buffer of the probes to storageBinding.
        void Bind(std::uint32_t unit, std::uint32_t storageBinding) const;

        [[nodiscard]] int GetCount() const noexcept { return static_cast<int>(m_placements.size()); }
        [[nodiscard]] std::span<const ReflectionProbePlacement> GetPlacements() const noexcept { return m_placements; }

        // The bytes the cube maps take in video memory.
        [[nodiscard]] std::size_t GetVideoMemorySize() const noexcept;

    private:
        ReflectionProbes(GLShaderProgram filterProgram, std::vector<ReflectionProbePlacement> placements);
        void Release() noexcept;

        GLShaderProgram m_filterProgram;
        std::vector<ReflectionProbePlacement> m_placements;
        std::optional<GLBuffer> m_probeBuffer;

        // One cube map with all its levels the faces are drawn into, one probe after another, and the depth of the face
        // being drawn; the levels of every probe end up in one array of cube maps, which Lit.frag reads.
        std::uint32_t m_captureTexture = 0;
        std::uint32_t m_captureDepth = 0;
        std::uint32_t m_captureFramebuffer = 0;
        std::uint32_t m_probeTextures = 0;

        bool m_isCaptured = false;
    };
}
