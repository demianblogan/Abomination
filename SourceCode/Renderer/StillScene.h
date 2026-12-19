#pragma once

#include "Renderer/RenderSettings.h"

#include <glm/mat4x4.hpp>

#include <array>

namespace Abomination::Renderer
{
    // The passes of a frame whose result a still scene keeps (see StillScene).
    enum class StillPass
    {
        // The occlusion of the corners (AmbientOcclusion), from the depth of the scene.
        AmbientOcclusion,
        // The map of the clouds the sky reads (Clouds): it stops moving.
        Clouds,
        // The beams of the sun walked through the fog (SunShafts); they are still added over every frame.
        SunShafts,
        // The picture the puddles reflect (ScreenReflections).
        ScreenReflections,
        // How bright the scene is (EyeAdaptation): the exposure stays where it settled.
        EyeAdaptation,
    };

    inline constexpr int StillPassCount = 5;

    // How many frames a pass runs before its result is kept. The occlusion, the beams and the reflected picture are made
    // whole in one frame. The clouds blend every frame into the frames before (see Clouds::Update): 16 frames settle the
    // noise of their walks. The exposure follows the light over a few seconds (see EyeAdaptationSettings): 300 frames
    // are 5 seconds at 60 FPS, more at a lower rate.
    [[nodiscard]] int GetStillPassFrameCount(StillPass pass) noexcept;

    // A scene that stands still: the one behind the main menu, whose camera never moves, nor do its walls and models.
    // Several passes of a frame make the same picture there every frame, so each runs only until its result is made and
    // is kept afterwards: in the main menu on the Intel laptop they took about 9 ms of a 37 ms frame. What does move
    // there (the fire, its light, the smoke, the fog) is still drawn every frame.
    // The kept results are made again when anything they come from changes: the render settings (the options of the
    // menu change them at once), the size of the scene, the camera; and when the scene starts standing still.
    class StillScene
    {
    public:
        // At the start of every frame, before any pass: whether the scene stands still this frame, and what the kept
        // results depend on.
        void BeginFrame(bool isStill, const RenderSettings& settings, int sceneWidth, int sceneHeight,
                        const glm::mat4& viewMatrix);

        // Whether the scene stands still this frame.
        [[nodiscard]] bool IsStill() const noexcept;

        // Whether the pass must run this frame: always in a scene that moves; in a still one until it has run its frames
        // (see GetStillPassFrameCount).
        [[nodiscard]] bool NeedsPass(StillPass pass) const noexcept;

        // Counts a frame the pass ran and made its result in (not one it was off in, or had nothing to make it from).
        void CountPass(StillPass pass) noexcept;

    private:
        bool m_isStill = false;
        RenderSettings m_settings;
        int m_sceneWidth = 0;
        int m_sceneHeight = 0;
        glm::mat4 m_viewMatrix{0.0f};

        // The frames every pass has run since the kept results were last forgotten.
        std::array<int, StillPassCount> m_passFrames{};
    };
}
