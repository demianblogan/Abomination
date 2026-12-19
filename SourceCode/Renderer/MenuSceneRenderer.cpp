#include "Renderer/MenuSceneRenderer.h"

#include "Renderer/OpenGL/GLDebugGroup.h"

namespace Abomination::Renderer
{
    void MenuSceneRenderer::Load(TextureStore& textures)
    {
        m_title = textures.Load("UI/Images/MainTitle.png", Core::AssetLifetime::Global, TextureEncoding::Raw,
                                TextureFiltering::Smooth);
        m_titleMasks = textures.Load("UI/Images/MainTitleGlow.png", Core::AssetLifetime::Global, TextureEncoding::Raw,
                                     TextureFiltering::Smooth);
    }

    StillScene& MenuSceneRenderer::GetStillScene() noexcept
    {
        return m_stillScene;
    }

    int MenuSceneRenderer::Draw(const RenderAssets& assets, const SystemShaders& shaders, glm::vec2 screenSize,
                                float timeShown, float titleOpacity, std::span<const MenuFogPatch> fogs) const
    {
        int drawCallCount = 0;
        {
            GLDebugGroup group("Menu title");
            drawCallCount += m_titleRenderer.Draw(screenSize, timeShown, titleOpacity, assets.textures.Get(m_title),
                                                  assets.textures.Get(m_titleMasks), assets.shaders.Get(shaders.menuTitle));
        }
        {
            GLDebugGroup group("Menu fog");
            drawCallCount += m_fogRenderer.Draw(fogs, screenSize, timeShown, assets.shaders.Get(shaders.menuFog));
        }
        return drawCallCount;
    }
}
