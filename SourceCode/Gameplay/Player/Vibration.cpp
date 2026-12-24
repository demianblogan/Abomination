#include "Gameplay/Player/Vibration.h"

#include <algorithm>

namespace Abomination::Gameplay
{
    namespace
    {
        // How an event feels: how long it lasts (seconds) and how much of each motor it takes.
        struct VibrationShape
        {
            float duration = 0.0f;
            float heavy = 0.0f;
            float light = 0.0f;
        };

        // In the order of VibrationEvent. The motors need some 50 ms to get going, so nothing is shorter than a tenth of a
        // second. The shot is a deep kick with a crack in it, the axe a short hard knock, a landing a dull thud.
        // The ticks of the wheel and of the menus are mostly the light motor: a click under the fingers, not a blow.
        constexpr std::array<VibrationShape, VibrationEventCount> Shapes = {{
            {.duration = 0.28f, .heavy = 1.0f, .light = 0.7f},
            {.duration = 0.15f, .heavy = 0.7f, .light = 1.0f},
            {.duration = 0.30f, .heavy = 1.0f, .light = 0.5f},
            {.duration = 0.16f, .heavy = 1.0f, .light = 0.2f},
            {.duration = 0.90f, .heavy = 1.0f, .light = 0.4f},
            {.duration = 0.10f, .heavy = 0.3f, .light = 1.0f},
            {.duration = 0.10f, .heavy = 0.3f, .light = 1.0f},
            {.duration = 0.12f, .heavy = 0.5f, .light = 1.0f},
            {.duration = 0.14f, .heavy = 0.5f, .light = 1.0f},
        }};

        // An event is felt fully for this share of its duration, then it dies away evenly.
        constexpr float FullShare = 0.4f;
    }

    void StartVibration(Vibration& vibration, VibrationEvent event, float scale) noexcept
    {
        vibration.playing[static_cast<std::size_t>(event)] = {.time = 0.0f, .scale = scale};
    }

    void StopVibration(Vibration& vibration) noexcept
    {
        vibration.playing = {};
        vibration.isTried = false;
    }

    VibrationLevels UpdateVibration(Vibration& vibration, float deltaTime, bool isGamePaused) noexcept
    {
        VibrationLevels levels;
        bool isAnyPlaying = false;
        for (std::size_t event = 0; event < VibrationEventCount; ++event)
        {
            Vibration::Playing& playing = vibration.playing[event];
            if (playing.time < 0.0f)
                continue;
            const auto kind = static_cast<VibrationEvent>(event);
            if (isGamePaused && kind != VibrationEvent::MenuMove && kind != VibrationEvent::MenuPress)
                continue;

            const VibrationShape& shape = Shapes[event];
            const float progress = playing.time / shape.duration;
            if (progress >= 1.0f)
            {
                playing.time = -1.0f;
                continue;
            }
            playing.time += deltaTime;
            isAnyPlaying = true;

            const float fade = std::min((1.0f - progress) / (1.0f - FullShare), 1.0f);
            const float strength = std::clamp(vibration.strengths[event] * playing.scale, 0.0f, 1.0f) * fade;
            levels.heavy = std::max(levels.heavy, strength * shape.heavy);
            levels.light = std::max(levels.light, strength * shape.light);
        }
        vibration.isTried = vibration.isTried && isAnyPlaying;
        return levels;
    }
}
