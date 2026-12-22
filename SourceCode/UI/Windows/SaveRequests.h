#pragma once

namespace Abomination::UI
{
    // The Save buttons of the debug windows. A button only sets its request; the application writes the file at the
    // start of the next frame, not in the middle of drawing the overlay, and clears the request.
    struct SaveRequests
    {
        // The settings of all the Graphics windows (see Renderer::BindRenderSettings).
        bool graphics = false;

        // The color grade of the episode, from the Post effects window (see Renderer::BindColorGrade).
        bool colorGrade = false;

        // The tuning of the Player, Enemies and World windows (see Gameplay::BindPlayerSettings and the others).
        bool player = false;
        bool enemies = false;
        bool world = false;

        // The volume of every sound tuned by ear in the Audio window (see Audio::SoundTuning).
        bool sounds = false;
    };
}
