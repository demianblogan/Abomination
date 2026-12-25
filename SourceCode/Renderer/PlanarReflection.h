#pragma once

#include "Renderer/Camera/View.h"
#include "Renderer/OpenGL/GLFramebuffer.h"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <optional>

namespace Abomination::Renderer
{
    // The world mirrored in a level surface of water: drawn from the eyes turned upside down under the water, it is the
    // picture the water reflects, and every point of it lies on the screen where its reflection is seen (see Water.frag).
    //
    //      eyes                 a point of the world and its reflection meet the water where the ray from the eyes
    //        \      * tower      to the mirrored point crosses it: so the picture of the mirrored eyes, read at the
    //   ~~~~~~\~~~~/~~~~ water   pixel of the water, holds what that pixel reflects. What is under the water is cut
    //          \  /              away (a clip plane), or the mirrored eyes would see it in front of the reflection.
    //           \/
    //      mirrored eyes
    //
    // The lake is drawn at a third of the width and height of the scene (a ninth of its pixels): the ripples blur it
    // anyway. The creatures in the puddles (see PuddleMirror) are drawn at the size of the scene: a puddle lies still.

    // The matrix that mirrors the world in the level plane y = height (y of the world up): y goes to 2 * height - y.
    [[nodiscard]] glm::mat4 CalculateMirrorMatrix(float height);

    // The matrix that mirrors the world in the plane through point with this normal (length 1).
    [[nodiscard]] glm::mat4 CalculateMirrorMatrix(const glm::vec3& point, const glm::vec3& normal);

    // view seen in the mirror of the water at height: the world is mirrored first, then seen as before. A mirrored world
    // turns its faces inside out (their corners go round the other way), so the front faces must be clockwise while it is
    // drawn (glFrontFace).
    [[nodiscard]] View MirrorView(const View& view, float height);

    // The same in the plane through point with this normal (a tilted puddle).
    [[nodiscard]] View MirrorView(const View& view, const glm::vec3& point, const glm::vec3& normal);

    class PlanarReflection
    {
    public:
        // Draws go into the picture of the reflection from now on, width x height pixels (made again when the size
        // changes), cleared to clearColor.
        void Begin(int width, int height, const glm::vec4& clearColor);

        void BindColorTexture(std::uint32_t unit) const;

        [[nodiscard]] bool IsCreated() const noexcept { return m_framebuffer.has_value(); }

    private:
        std::optional<GLFramebuffer> m_framebuffer;
    };
}
