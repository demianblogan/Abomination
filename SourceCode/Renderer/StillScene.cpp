#include "Renderer/StillScene.h"

#include <glm/gtc/epsilon.hpp>

#include <cstddef>

namespace Abomination::Renderer
{
    namespace
    {
        // How far a number of the view matrix may move and the camera still count as standing: the camera of the menu is
        // placed again every frame, between two ticks (see Application::Render), and could differ in the last bits.
        constexpr float ViewTolerance = 1e-4f;

        [[nodiscard]] bool IsSameView(const glm::mat4& first, const glm::mat4& second)
        {
            for (glm::length_t column = 0; column < 4; ++column)
                if (!glm::all(glm::epsilonEqual(first[column], second[column], ViewTolerance)))
                    return false;
            return true;
        }
    }

    int GetStillPassFrameCount(StillPass pass) noexcept
    {
        switch (pass)
        {
            case StillPass::Clouds:
                return 16;
            case StillPass::EyeAdaptation:
                return 300;
            default:
                return 1;
        }
    }

    void StillScene::BeginFrame(bool isStill, const RenderSettings& settings, int sceneWidth, int sceneHeight,
                                const glm::mat4& viewMatrix)
    {
        const bool isSame = isStill && m_isStill && settings == m_settings && sceneWidth == m_sceneWidth &&
                            sceneHeight == m_sceneHeight && IsSameView(viewMatrix, m_viewMatrix);
        m_isStill = isStill;
        // Copied only when it changed: the settings are a few hundred bytes, compared every frame anyway.
        if (!isSame)
        {
            m_passFrames.fill(0);
            m_settings = settings;
            m_sceneWidth = sceneWidth;
            m_sceneHeight = sceneHeight;
            m_viewMatrix = viewMatrix;
        }
    }

    bool StillScene::IsStill() const noexcept
    {
        return m_isStill;
    }

    bool StillScene::NeedsPass(StillPass pass) const noexcept
    {
        return !m_isStill || m_passFrames[static_cast<std::size_t>(pass)] < GetStillPassFrameCount(pass);
    }

    void StillScene::CountPass(StillPass pass) noexcept
    {
        int& frames = m_passFrames[static_cast<std::size_t>(pass)];
        if (m_isStill && frames < GetStillPassFrameCount(pass))
            ++frames;
    }
}
