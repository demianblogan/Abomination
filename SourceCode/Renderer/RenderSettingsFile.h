#pragma once

namespace Abomination::Core
{
    class SettingsFile;
}

namespace Abomination::Renderer
{
    struct RenderSettings;

    // The graphics settings file (Assets/Settings/Graphics.settings, see Core::SettingsFile): what the Graphics windows
    // change and the Save button keeps, so the game starts with it. Grouped by name: "bloom.strength = 0.04".
    //
    // The debug views (wireframe, the axes, the lights, the shading view, the sun preview, the aberration test) are left
    // out: a game should never start in one of them. So is the color grade, which has a file of its own per episode;
    // only whether it is on is here.
    void BindRenderSettings(Core::SettingsFile& file, RenderSettings& settings);
}
