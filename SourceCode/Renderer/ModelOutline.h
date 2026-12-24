#pragma once

#include "Renderer/Sprites/SpriteRenderer.h"

#include <entt/entt.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace Abomination::Renderer
{
    class GLShaderProgram;
    struct RenderAssets;
    struct View;

    // Component: the model of the entity (see ModelRenderer) has a glowing line around it on the screen, so it catches the
    // eye: the things to pick up.
    struct ModelOutline
    {
        // sRGB, the way it was picked.
        glm::vec3 color{1.0f};
    };

    // How wide the line is on a screen 1080 pixels high, and from how far on it gets thinner until it is gone (meters).
    inline constexpr float ModelOutlineWidth = 2.5f;
    inline constexpr float ModelOutlineThinningDistance = 20.0f;
    inline constexpr float ModelOutlineLongestDistance = 40.0f;

    // The width of the line around a model distance meters from the eyes, in pixels of a scene sceneHeight pixels high.
    [[nodiscard]] float CalculateModelOutlineWidth(float distance, float sceneHeight);

    // Draws the lines around every model with a ModelOutline, into the finished solid scene whose framebuffer is bound
    // (sceneSize pixels), with program (Shaders/ModelOutline).
    //
    // The model is drawn 8 times in the flat color of the line, moved on the screen by the width of the line up, down, to
    // the sides and to the corners, and pushed back in depth right behind the model: where the model is, it covers the
    // copies, and only their edges are seen around it. So the line has no gaps at the hard edges of a model (as one made
    // by swelling the model along its normals has), and what stands before the model hides the line too.
    //
    // exposureToCancel: the line has the same brightness on the screen in the dark hall as in the sun (see
    // ScreenExposure); the buffer of eye adaptation must be bound. Returns the number of draw calls.
    int DrawModelOutlines(const entt::registry& registry, const View& view, float interpolationFactor,
                          const RenderAssets& assets, const GLShaderProgram& program, const glm::vec2& sceneSize,
                          const ScreenExposure& exposureToCancel);
}
