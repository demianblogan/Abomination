#pragma once

namespace Abomination::Renderer
{
    class EyeAdaptation;
    struct RenderSettings;
    struct RenderStatistics;
    struct Sun;
}

namespace Abomination::World
{
    struct LevelMeshStatistics;
}

namespace Abomination::UI
{
    // The lightmap of the level as the Renderer window shows it: whether one is loaded, how far a running bake is, and the
    // buttons that start or stop a bake. The buttons only set the requests; the application acts on them after the
    // overlay is drawn.
    struct LightmapControls
    {
        bool isLoaded = false;
        bool isBaking = false;

        // The part of the faces baked (0..1) and the seconds since the bake started.
        float progress = 0.0f;
        float elapsedSeconds = 0.0f;

        // How carefully the next bake goes (see Baking::BakeQuality): a draft is several times faster and rougher.
        bool isDraft = false;

        bool isBakeRequested = false;
        bool isCancelRequested = false;
    };

    // The Renderer window of the debug overlay (Renderer in the menu bar): how the scene is drawn (solid or wireframe,
    // world axes), the sun of the level, how much the last frame drew (draw calls, triangles), the numbers of the loaded
    // level, its lightmap and a button that loads the map again. The button only sets isLevelReloadRequested: the
    // application reloads at the start of the next frame, not in the middle of drawing the overlay.
    //
    // Draws the window while *isOpen is true; its close button sets *isOpen to false.
    // eyeAdaptation (may be nullptr) gives the histogram of the brightness of the frame.
    void DrawRendererWindow(bool* isOpen, Renderer::RenderSettings& settings, const Renderer::RenderStatistics& statistics,
                            const Renderer::EyeAdaptation* eyeAdaptation,
                            const World::LevelMeshStatistics& levelStatistics, bool& isLevelReloadRequested,
                            LightmapControls& lightmap, Renderer::Sun& sun);
}
