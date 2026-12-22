#pragma once

#include "Core/Math/Random.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>

namespace Abomination
{
    // The sounds of the place behind the main menu that come now and then over the wind: a fly passing close by, a crow
    // far away. Only when and where they sound is decided here (so it can be tested); the application plays them.
    //
    // A pause of a random length goes before every sound, so they never come in a beat the ear would catch.
    class MenuAmbience
    {
    public:
        enum class Kind
        {
            Fly,
            Crow,
        };

        // A sound to play now: what, where, how high and how loud.
        struct Call
        {
            Kind kind = Kind::Fly;
            // From the ears, in meters: x to the right, y up, z ahead (see Application::UpdateMenuBackground).
            glm::vec3 offset{0.0f};
            // Times the pitch of the sound: another fly, another crow.
            float pitch = 1.0f;
            // Times the volume of the sound.
            float volume = 1.0f;
        };

        // The pause before a sound, seconds: at least, at most.
        static constexpr float ShortestPause = 8.0f;
        static constexpr float LongestPause = 20.0f;

        // A fly passes this close to the ears (meters to the side); a crow calls this far away, a little ahead, up in the
        // trees and the sky.
        static constexpr float FlyNearest = 1.5f;
        static constexpr float FlyFarthest = 3.0f;
        static constexpr float CrowNearest = 10.0f;
        static constexpr float CrowFarthest = 18.0f;

        explicit MenuAmbience(std::uint32_t seed);

        // Starts over: a whole pause before the next sound (the main menu shown again).
        void Restart();

        // Once per frame while the sounds of the place are heard, with the real length of the frame (seconds). Returns
        // the sound to play once its pause is over, and starts the next pause.
        [[nodiscard]] std::optional<Call> Update(float deltaTime);

    private:
        Core::Random m_random;
        // Seconds until the next sound.
        float m_timeLeft = 0.0f;
    };
}
