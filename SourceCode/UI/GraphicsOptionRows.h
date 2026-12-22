#pragma once

#include "UI/DisplayOptionRows.h"
#include "UI/GameOptions.h"

#include <span>
#include <string_view>

namespace Abomination::Renderer
{
    struct RenderSettings;
}

namespace Abomination::UI
{
    // The tabs of the Graphics page, in the strip under its title from the left.
    enum class GraphicsTab
    {
        // FIELD OF VIEW, UPSCALING, RENDER SCALE, ANTI-ALIASING.
        View,
        // DYNAMIC SHADOWS, CLOUDS, LIGHT SHAFTS, AMBIENT OCCLUSION, WATER REFLECTIONS, SCREEN REFLECTIONS.
        Lighting,
        // BLOOM, MOTION BLUR, VIGNETTE, CHROMATIC ABERRATION, FILM GRAIN.
        PostEffects,
    };

    inline constexpr int GraphicsTabCount = 3;

    // The most rows a tab has: the page has this many, and hides the ones a tab does not use.
    inline constexpr int MaxGraphicsRowCount = 6;

    // The rows of the Graphics page, like those of the Display page (see DisplayOptionRows): kept apart from RmlUi, so
    // they can be tested. Rows are counted from 0 at the top of their tab.
    [[nodiscard]] int GetGraphicsRowCount(GraphicsTab tab);

    // The name of a row (upper case, as the menu shows it), and the row as it shows the options. With FSR 3 RENDER SCALE
    // offers its presets (NATIVE AA 100% to ULTRA PERF. 33%) and ANTI-ALIASING is grey, saying FSR 3; SCREEN REFLECTIONS
    // is grey with ambient occlusion off.
    [[nodiscard]] std::string_view GetGraphicsRowName(GraphicsTab tab, int row);
    [[nodiscard]] OptionRowView DescribeGraphicsRow(GraphicsTab tab, int row, const GraphicsOptions& options);

    // Moves the value of a row a step (-1 back, 1 on), round past the ends if wraps (see ChangeDisplayRow). A grey row
    // does not change. Returns whether the options changed.
    bool ChangeGraphicsRow(GraphicsTab tab, int row, int step, bool wraps, GraphicsOptions& options);

    [[nodiscard]] OptionHint GetGraphicsRowHint(GraphicsTab tab, int row);

    // The render scales the RENDER SCALE row offers with an upscaling (percent of the screen, from the smallest), and the
    // place of the one the options have among them (the closest one, if they have another).
    [[nodiscard]] std::span<const int> GetRenderScales(GraphicsUpscaling upscaling);
    [[nodiscard]] std::size_t FindRenderScaleIndex(const GraphicsOptions& options);

    // Sets the renderer as the options say: the size of the shadow maps, the steps of the clouds, the effects on or off.
    // What the options do not cover (the strengths, the fog, the debug views) is left as it is.
    void ApplyGraphicsOptions(const GraphicsOptions& options, Renderer::RenderSettings& settings);
}
