#pragma once

#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/MenuFogRenderer.h"
#include "Renderer/MenuTitleRenderer.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/StillScene.h"

#include <glm/vec2.hpp>

#include <span>

namespace Abomination::Renderer
{
    // What the scene behind the main menu has of its own, apart from the renderer of the levels: the title of the game
    // and the fog behind the items under the mouse, drawn over the finished scene and under the interface; and what the
    // scene keeps from frame to frame, because it stands still (see StillScene). The scene itself (Maps/MainMenu.map) is
    // drawn like a level, by Application::Render. Requires a current OpenGL context. Not copyable.
    class MenuSceneRenderer
    {
    public:
        // Loads the pictures of the title, for the whole game: in the sRGB values of the screen like the interface (Raw),
        // soft at any size (Smooth).
        void Load(TextureStore& textures);

        // What the scene keeps while it stands still. The passes of Application::Render ask it whether they must run.
        [[nodiscard]] StillScene& GetStillScene() noexcept;

        // Draws the title, then the patches of fog over it, onto the screen bound now, of screenSize pixels. timeShown:
        // seconds the menu has been seen (the smoke of the title and the fog move by it); titleOpacity: 0..1 (the title
        // fades on the pages under the main one, see UI::MainMenu). Returns the number of draw calls.
        int Draw(const RenderAssets& assets, const SystemShaders& shaders, glm::vec2 screenSize, float timeShown,
                 float titleOpacity, std::span<const MenuFogPatch> fogs) const;

    private:
        MenuTitleRenderer m_titleRenderer;
        MenuFogRenderer m_fogRenderer;

        // The picture of the title and the soft masks of its outline and glow.
        TextureHandle m_title;
        TextureHandle m_titleMasks;

        StillScene m_stillScene;
    };
}
