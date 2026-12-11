#pragma once

#include "UI/Windows/SaveRequests.h"

#include <array>
#include <cstddef>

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
    // The lightmap of the level as the Lighting window shows it: whether one is loaded, how far a running bake is, and the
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

    // Everything the Graphics windows change or show. The overlay fills it from its own context every frame.
    struct GraphicsWindowsContext
    {
        Renderer::RenderSettings& settings;
        const Renderer::RenderStatistics& statistics;
        // Gives the histogram of the brightness of the frame (Post effects); nullptr without it.
        const Renderer::EyeAdaptation* eyeAdaptation;
        const World::LevelMeshStatistics& levelStatistics;
        // Set by the Reload button (Debug views): the application reloads the map at the start of the next frame, not in
        // the middle of drawing the overlay.
        bool& isLevelReloadRequested;
        LightmapControls& lightmap;
        Renderer::Sun& sun;
        // Set by the Save buttons: "Save graphics" under every window but Debug views, "Save grade" in Post effects.
        SaveRequests& saveRequests;
    };

    // The windows of the Graphics menu of the debug overlay, one per kind of setting, in the order of the menu:
    //   Lighting              - the sun, the sky, the ambient light, ambient occlusion, the lightmap bake, parallax;
    //   Shadows               - the flashlight, the weapon, the sun shadows of what moves, the light shafts;
    //   Sky & Fog             - the fog of the map and the volumetric clouds;
    //   Post effects          - tone mapping, eye adaptation, bloom, the color grade, motion blur, the film look;
    //   Anti-aliasing & Scale - FXAA, specular anti-aliasing, the render scale and its upscaling (FSR);
    //   Debug views           - wireframe, axes, lights, the shading views, what the frame and the level cost, Reload.
    enum class GraphicsWindow
    {
        Lighting,
        Shadows,
        SkyAndFog,
        PostEffects,
        AntiAliasingAndScale,
        DebugViews,
        Count
    };

    // Whether each Graphics window is open, indexed by GraphicsWindow.
    using GraphicsWindowFlags = std::array<bool, static_cast<std::size_t>(GraphicsWindow::Count)>;

    // The name of a window: its item in the Graphics menu and its title.
    [[nodiscard]] const char* GetGraphicsWindowName(GraphicsWindow window);

    // Draws every open Graphics window. The close button of a window sets its flag in isOpen to false.
    void DrawGraphicsWindows(GraphicsWindowFlags& isOpen, const GraphicsWindowsContext& context);
}
