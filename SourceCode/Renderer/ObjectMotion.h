#pragma once

#include <entt/entt.hpp>
#include <glm/mat4x4.hpp>

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace Abomination::Renderer
{
    // Where the things that move by themselves were drawn the frame before: a dog walking, its legs in their pose, a door
    // swinging, a bush in the wind. The depth prepass writes from it how far every pixel moved with its object (see
    // DrawDepthPrepass); the anti-aliasing adds that to what the camera explains (see TemporalAntiAliasing), so a running
    // dog leaves no ghost behind it. Needs no OpenGL.
    class ObjectMotion
    {
    public:
        // Where an object was the frame before: its placement in the world and its joints (empty without a pose).
        struct Previous
        {
            glm::mat4 placement{1.0f};
            std::span<const glm::mat4> joints;
        };

        // A new frame: what is tracked from now on is this frame's; what was tracked the frame before becomes the previous.
        // windTime: the time of the wind of this frame (see SceneLighting::windTime).
        void BeginFrame(float windTime);

        // An object drawn this frame at placement in the pose joints: where it was the frame before. An object not drawn
        // then (it came into view, it was just made) was where it is: it did not move. A second call in the same frame
        // (another pass draws it again) gives the same answer.
        [[nodiscard]] Previous Track(entt::entity entity, const glm::mat4& placement, std::span<const glm::mat4> joints = {});

        // The time of the wind of the frame before (this frame's at the first).
        [[nodiscard]] float GetPreviousWindTime() const noexcept { return m_previousWindTime; }

        // How many objects are remembered (those drawn this frame or the one before). For the tests.
        [[nodiscard]] std::size_t GetTrackedCount() const noexcept { return m_entries.size(); }

    private:
        struct Entry
        {
            glm::mat4 placement{1.0f};
            glm::mat4 previousPlacement{1.0f};
            std::vector<glm::mat4> joints;
            std::vector<glm::mat4> previousJoints;
            // The frame it was last tracked in (frames count from 1: 0 is never).
            std::uint64_t frame = 0;
        };

        std::unordered_map<entt::entity, Entry> m_entries;
        std::uint64_t m_frame = 0;
        float m_windTime = 0.0f;
        float m_previousWindTime = 0.0f;
        bool m_hasWindTime = false;
    };
}
