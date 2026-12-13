#include "Renderer/ScreenReflections.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"

#include <cassert>

namespace Abomination::Renderer
{
    namespace
    {
        // Half of a size, rounded up (the last texel covers the last pixel of an odd size).
        int Halve(int size) noexcept
        {
            return (size + 1) / 2;
        }
    }

    void ScreenReflections::Capture(const SceneFramebuffer& scene, const glm::mat4& worldToClip)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Screen reflections history");
        const int width = Halve(scene.GetWidth());
        const int height = Halve(scene.GetHeight());
        if (width <= 0 || height <= 0)
            return;
        if (!m_history.has_value() || m_history->GetWidth() != width || m_history->GetHeight() != height)
            m_history = GLFramebuffer::Create(width, height, "Screen reflections: history");

        // Shrunk to half by the blit, each texel blended from the pixels it covers.
        scene.BlitColorTo(*m_history);
        m_historyWorldToClip = worldToClip;
        m_hasHistory = true;
    }

    bool ScreenReflections::HasHistory(int sceneWidth, int sceneHeight) const noexcept
    {
        return m_hasHistory && m_history.has_value() && m_history->GetWidth() == Halve(sceneWidth) &&
               m_history->GetHeight() == Halve(sceneHeight);
    }

    void ScreenReflections::BindHistory(std::uint32_t unit) const
    {
        assert(m_history.has_value());
        m_history->BindColorTexture(unit);
    }
}
