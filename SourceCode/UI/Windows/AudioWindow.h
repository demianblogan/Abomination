#pragma once

#include "Audio/AudioEngine.h"

#include <glm/vec3.hpp>

namespace Abomination::UI
{
    // The Audio window of the debug overlay (Audio in the menu bar): the sound card, how many voices play, the master
    // volume and the volume of every group, every sound by its group (the sound events and the streams, the music and the
    // wind) with its volume tuned by ear, kept by Save in a file the game reads (see Audio::SoundTuning), the loaded files
    // (each can be played), and a test sound in 3D.
    //
    // The test sound shows what 3D sound does: it is placed in front of the camera and repeats; walk around it, turn away
    // from it, go farther: it moves between the ears and gets quieter with distance.
    class AudioWindow
    {
    public:
        // Draws the window while *isOpen is true; its close button sets *isOpen to false. isSaveRequested: set by the
        // button that saves the tuning of the sounds (see SaveRequests).
        void Draw(bool* isOpen, Audio::AudioEngine& audio, bool& isSaveRequested);

    private:
        void DrawTestSound(Audio::AudioEngine& audio);
        static void DrawVolumes(Audio::AudioEngine& audio);
        static void DrawEverySound(Audio::AudioEngine& audio, bool& isSaveRequested);
        static void DrawSoundList(Audio::AudioEngine& audio);

        // The repeating test sound, if one is placed, and where it is.
        Audio::VoiceId m_testVoice;
        glm::vec3 m_testPosition{0.0f};
        bool m_isTestSoundPlaced = false;
    };
}
