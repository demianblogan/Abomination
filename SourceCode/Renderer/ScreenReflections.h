#pragma once

#include "Renderer/OpenGL/GLFramebuffer.h"
#include "Renderer/SceneFramebuffer.h"

#include <glm/mat4x4.hpp>

#include <cstdint>
#include <optional>

namespace Abomination::Renderer
{
    // Screen-space reflections: what a smooth surface (a puddle, wet stone, blood) reflects, found in the picture itself.
    // The reflection probes saw the world once, from a few points, without the dogs, the fires as they burn now or the
    // player's own shots; the screen has all of that, wherever the reflected ray meets something on it.
    //
    //   eyes          the ray from the eyes bounces off the puddle and is walked along in steps; each step is
    //     \   wall    projected onto the screen and compared with the depth of the scene there (the depth of the
    //      \  |       ambient occlusion, half the size of the scene, drawn before it): where the ray first goes behind
    //       \ |       a surface, it has hit it, and the color of the screen there is what the puddle reflects.
    //   ~~~~~\/~~~~~
    //
    // The scene is being drawn while the puddle is, so its colors are those of the last frame (history): the hit point is
    // carried into the last frame's screen by the last frame's matrix. Where the ray leaves the screen, goes back towards
    // the eyes or finds nothing, the probes stay (see Lit.frag).
    //
    // The history is half the width and height of the scene (a quarter of its pixels): a reflection in murky water is
    // soft anyway. Taken after the world, the sky, the water and the effects, before the weapon in the hands (which the
    // depth does not hold, so a reflected ray would find the weapon's colors over the floor behind it). Requires a
    // current OpenGL context. Move-only.
    class ScreenReflections
    {
    public:
        // Takes the picture of scene as the history of the next frame, and worldToClip (the projection times the view of
        // this frame), which carries a point of the world onto that picture.
        void Capture(const SceneFramebuffer& scene, const glm::mat4& worldToClip);

        // Forgets the history (a new level, a jump of the camera): until the next Capture there is none.
        void Reset() noexcept { m_hasHistory = false; }

        // Whether there is a history of the size scene needs (half of sceneWidth x sceneHeight, rounded up).
        [[nodiscard]] bool HasHistory(int sceneWidth, int sceneHeight) const noexcept;

        // Connects the history to a texture unit, and the matrix that takes a point of the world onto it.
        void BindHistory(std::uint32_t unit) const;
        [[nodiscard]] const glm::mat4& GetHistoryWorldToClip() const noexcept { return m_historyWorldToClip; }

    private:
        std::optional<GLFramebuffer> m_history;
        glm::mat4 m_historyWorldToClip{1.0f};
        bool m_hasHistory = false;
    };
}
