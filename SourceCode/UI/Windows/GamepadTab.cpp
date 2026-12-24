#include "UI/Windows/GamepadTab.h"

#include "Gameplay/Camera/StickLook.h"
#include "Gameplay/Player/Vibration.h"
#include "UI/Widgets.h"

#include <imgui.h>

#include <cstddef>

namespace Abomination::UI
{
    void DrawGamepadTab(Gameplay::Vibration& vibration, Gameplay::StickLookSettings& stickLook)
    {
        ImGui::SeparatorText("Vibration");
        for (std::size_t index = 0; index < Gameplay::VibrationEventCount; ++index)
        {
            // The buttons are all called Try: ImGui tells them apart by the number pushed.
            ImGui::PushID(static_cast<int>(index));
            if (ImGui::Button("Try"))
            {
                vibration.isTried = true;
                Gameplay::StartVibration(vibration, static_cast<Gameplay::VibrationEvent>(index));
            }
            ImGui::SetItemTooltip("Vibrates now, whatever is played with.");
            ImGui::SameLine();
            float percent = vibration.strengths[index] * 100.0f;
            if (DrawSlider(Gameplay::VibrationEventNames[index].data(), percent, 0.0f, 100.0f, "%.0f%%"))
                vibration.strengths[index] = percent / 100.0f;
            ImGui::PopID();
        }
        if (ImGui::Button("Reset vibration"))
            vibration.strengths = Gameplay::Vibration{}.strengths;

        ImGui::SeparatorText("Right stick");
        DrawDegreeSlider("Turn speed", stickLook.yawSpeed, 60.0f, 400.0f, "%.0f deg/s",
                         "How fast the view turns to the sides with the stick fully pushed.");
        DrawDegreeSlider("Look up/down speed", stickLook.pitchSpeed, 40.0f, 300.0f, "%.0f deg/s");
        DrawSlider("Curve", stickLook.exponent, 1.0f, 4.0f, "%.1f",
                   "1: the speed grows evenly with the push. Bigger: small pushes turn slower and aim finer.");
        DrawSlider("Edge boost", stickLook.boost, 1.0f, 3.0f, "x%.2f",
                   "The stick held at the edge to a side turns up to this many times faster.");
        DrawSlider("Boost delay", stickLook.boostDelay, 0.0f, 1.0f, "%.2f s", "How long at the edge until it grows faster.");
        DrawSlider("Boost growth", stickLook.boostDuration, 0.0f, 1.0f, "%.2f s", "How long the boost takes to come fully.");
        if (ImGui::Button("Reset stick"))
            stickLook = Gameplay::StickLookSettings{};
    }
}
