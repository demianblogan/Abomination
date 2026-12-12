#pragma once

#include <array>
#include <string_view>
#include <algorithm>

// Stained glass: faces of the level that let the light through in the color of their picture. The bake sends the sun and
// the sky through them (see Baking::BakeScene::faceTransmittances), and the lighting shader makes them glow with the light
// that falls on them from behind (see Material::transmission), so a window that throws green light on the floor glows
// green itself. Both use the same numbers from here.
namespace Abomination::Renderer
{
    // The textures of stained glass (their names in the map, without "Textures/" and ".png").
    inline constexpr std::array StainedGlassTextures = {std::string_view("Episode1/Window_CorpseGlass"),
                                                        std::string_view("Episode1/Window_RoseGlass")};

    // How much of the light passing through a whole pane its brightest color keeps. The picture of a stained-glass window
    // is dark (its average color is a dark green): light through glass that dark would hardly reach the floor, while real
    // stained glass glows. So the glass keeps the hue of its picture, scaled so that its average is this bright in its
    // brightest color: every texel lets through its own color times GlassClarity / (the brightest color of the average).
    inline constexpr float GlassClarity = 0.8f;

    // The same for the glow of the glass itself, seen from the hall (see Material::transmission): far less. Lit as
    // brightly as the light it lets through, a window in the dark hall was 20 times brighter than the walls, and the
    // exposure of the hall (see EyeAdaptation.h) made it a white blob without its picture, like the open door. An eye
    // looking at a window adapts to the window, the picture shows; the exposure of the game is one for the whole screen, so
    // the glass glows dimmer than the light it throws, and its picture stays visible.
    inline constexpr float GlassGlowClarity = 0.04f;

    [[nodiscard]] inline bool IsStainedGlass(std::string_view textureName)
    {
        return std::ranges::contains(StainedGlassTextures, textureName);
    }
}
