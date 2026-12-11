#include "UI/PerformanceOverlay.h"

#include "Core/BuildConfiguration.h"
#include "Core/Time/FrameLimiter.h"
#include "Core/Time/FrameStatistics.h"
#include "Core/Version.h"
#include "Platform/Window.h"
#include "UI/UIScale.h"

#include <imgui.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>

namespace Abomination::UI
{
    namespace
    {
        // Distance from the edges of the game window (or from the menu bar) to the box, in pixels.
        constexpr float WindowMargin = 10.0f;

        // Opacity of the background of the box: 0 is fully transparent, 1 is opaque.
        constexpr float BackgroundAlpha = 0.6f;

        // The width of the panel and the height of its graph, in pixels at 100% UI scale.
        constexpr float PanelWidth = 420.0f;
        constexpr float GraphHeight = 80.0f;

        // The top of the graph: 36 ms, a little above the budget of a frame at 30 FPS, so its line stays inside. A fixed
        // top keeps the scale stable, so the same frame time always has the same height; only a longer frame stretches it.
        constexpr float GraphTopFrameTime = 0.036f;

        // The frame budgets drawn as dashed lines across the graph: 60 FPS (16.7 ms) and 30 FPS (33.3 ms).
        constexpr float FrameBudgets[] = {1.0f / 60.0f, 1.0f / 30.0f};

        // The dashes of those lines and the gaps between them, in pixels at 100% UI scale.
        constexpr float DashLength = 4.0f;
        constexpr float DashGap = 3.0f;

        constexpr float MillisecondsPerSecond = 1000.0f;

        // Both boxes are only something to look at:
        //   NoDecoration       - no title bar, no scroll bar, no resize grip (closed from the Display menu);
        //   NoInputs           - the mouse goes through them to the game or to the windows under them;
        //   NoMove             - pinned to the corner;
        //   NoSavedSettings    - nothing to remember in imgui.ini, the position is set every frame;
        //   NoFocusOnAppearing - does not take the keyboard focus from the game when it appears;
        //   NoNav              - skipped by keyboard and gamepad navigation between ImGui windows.
        constexpr ImGuiWindowFlags BoxFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                              ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                              ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;

        // The frame time graph: one point per remembered frame, the oldest on the left, the newest on the right; the
        // height is the frame time, 0 at the bottom. Drawn by hand into the draw list of the window (ImGui::PlotLines
        // has no place for the dashed budget lines and the labels at the edges).
        void DrawFrameTimeGraph(const Core::FrameStatistics& frameStatistics)
        {
            // Dummy() takes the place of the graph in the layout of the window, like any widget would; the lines are then
            // drawn into that rectangle in screen coordinates (y grows downwards).
            const ImVec2 size(ImGui::GetContentRegionAvail().x, ScaleToUI(GraphHeight));
            const ImVec2 topLeft = ImGui::GetCursorScreenPos();
            const ImVec2 bottomRight(topLeft.x + size.x, topLeft.y + size.y);
            ImGui::Dummy(size);

            ImDrawList& drawList = *ImGui::GetWindowDrawList();
            drawList.AddRectFilled(topLeft, bottomRight, ImGui::GetColorU32(ImGuiCol_FrameBg));

            const std::span<const float> samples = frameStatistics.GetFrameTimeSamples();
            const float longestSample = samples.empty() ? 0.0f : std::ranges::max(samples);
            const float graphTop = std::max(GraphTopFrameTime, longestSample);

            // The height of a frame time on the screen: 0 s at the bottom edge, graphTop at the top edge.
            const auto toScreenY = [&](float frameTime) { return bottomRight.y - size.y * (frameTime / graphTop); };

            // The budgets: dashes across the whole width, each labelled just below its line at the right edge.
            const ImU32 budgetColor = ImGui::GetColorU32(ImGuiCol_TextDisabled);
            const float dashLength = ScaleToUI(DashLength);
            const float dashStep = dashLength + ScaleToUI(DashGap);
            for (const float budget : FrameBudgets)
            {
                const float y = toScreenY(budget);
                for (float x = topLeft.x; x < bottomRight.x; x += dashStep)
                    drawList.AddLine(ImVec2(x, y), ImVec2(std::min(x + dashLength, bottomRight.x), y), budgetColor);

                const std::string label = std::format("{:.1f} ms", budget * MillisecondsPerSecond);
                const float labelWidth = ImGui::CalcTextSize(label.c_str()).x;
                drawList.AddText(ImVec2(bottomRight.x - labelWidth - ScaleToUI(2.0f), y + 1.0f), budgetColor, label.c_str());
            }

            // The frame times. The samples are a ring buffer: the oldest is at GetOldestSampleIndex(), the ones after it
            // wrap around to the start of the buffer.
            const std::size_t sampleCount = samples.size();
            if (sampleCount >= 2)
            {
                const std::size_t oldestIndex = frameStatistics.GetOldestSampleIndex();
                const float stepX = size.x / static_cast<float>(sampleCount - 1);
                const ImU32 lineColor = ImGui::GetColorU32(ImGuiCol_PlotLines);
                ImVec2 previousPoint;
                for (std::size_t index = 0; index < sampleCount; ++index)
                {
                    const float frameTime = samples[(oldestIndex + index) % sampleCount];
                    const ImVec2 point(topLeft.x + stepX * static_cast<float>(index), toScreenY(frameTime));
                    if (index > 0)
                        drawList.AddLine(previousPoint, point, lineColor);
                    previousPoint = point;
                }
            }

            // The scale: the top at the top-left corner, 0 at the bottom-left corner.
            const ImU32 textColor = ImGui::GetColorU32(ImGuiCol_Text);
            const float padding = ScaleToUI(2.0f);
            const std::string topLabel = std::format("{:.0f} ms", graphTop * MillisecondsPerSecond);
            drawList.AddText(ImVec2(topLeft.x + padding, topLeft.y + padding), textColor, topLabel.c_str());
            drawList.AddText(ImVec2(topLeft.x + padding, bottomRight.y - ImGui::GetTextLineHeight() - padding), textColor,
                             "0");
        }

        void DrawPanelContents(const Core::FrameStatistics& frameStatistics, const Platform::Window& window,
                               const Core::FrameLimiter& frameLimiter, std::string_view GPUName)
        {
            const std::string_view buildConfiguration = Core::IsDebugBuild ? "Debug" : "Release";
            const std::string versionText =
                std::format("Abomination {} ({})", Core::GetGameVersionString(), buildConfiguration);
            ImGui::TextUnformatted(versionText.c_str());
            ImGui::TextUnformatted(GPUName.data(), GPUName.data() + GPUName.size());

            ImGui::Separator();

            // "{:.0f}" - no digits after the point, "{:.2f}" - two digits.
            const std::string FPSText = std::format("FPS: {:.0f}", frameStatistics.GetAverageFPS());
            const std::string frameTimeText =
                std::format("Frame time: {:.2f} ms (longest {:.2f} ms)",
                            frameStatistics.GetAverageFrameTime() * MillisecondsPerSecond,
                            frameStatistics.GetLongestFrameTime() * MillisecondsPerSecond);
            const std::string vSyncText = std::format("V-Sync: {}", Platform::GetVSyncModeName(window.GetVSyncMode()));
            const std::string limitText = std::format("FPS limit: {}", FormatFPSLimit(frameLimiter.GetMaxFPS()));
            ImGui::TextUnformatted(FPSText.c_str());
            ImGui::TextUnformatted(frameTimeText.c_str());
            ImGui::TextUnformatted(vSyncText.c_str());
            ImGui::TextUnformatted(limitText.c_str());

            DrawFrameTimeGraph(frameStatistics);
        }
    }

    void DrawPerformanceOverlay(PerformanceDisplay display, bool isMenuBarVisible,
                                const Core::FrameStatistics& frameStatistics, const Platform::Window& window,
                                const Core::FrameLimiter& frameLimiter, std::string_view GPUName)
    {
        if (display == PerformanceDisplay::Off)
            return;

        // Below the menu bar while it is shown; its height is the height of one line of ImGui widgets.
        // The calls before Begin() only affect the next window; ImGuiCond_Always applies them every frame.
        const float margin = ScaleToUI(WindowMargin);
        const float menuBarHeight = isMenuBarVisible ? ImGui::GetFrameHeight() : 0.0f;
        ImGui::SetNextWindowPos(ImVec2(margin, menuBarHeight + margin), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(BackgroundAlpha);

        if (display == PerformanceDisplay::FPSCounter)
        {
            // AlwaysAutoResize: the box is exactly as large as its one line.
            if (ImGui::Begin("FPS", nullptr, BoxFlags | ImGuiWindowFlags_AlwaysAutoResize))
                ImGui::Text("%.0f FPS", frameStatistics.GetAverageFPS());
            ImGui::End();
            return;
        }

        // A fixed width (the graph takes all of it); height 0 fits the height to the contents every frame.
        ImGui::SetNextWindowSize(ImVec2(ScaleToUI(PanelWidth), 0.0f), ImGuiCond_Always);
        if (ImGui::Begin("Performance", nullptr, BoxFlags))
            DrawPanelContents(frameStatistics, window, frameLimiter, GPUName);
        ImGui::End();
    }

    std::string FormatFPSLimit(int maxFPS)
    {
        if (maxFPS == 0)
            return "Unlimited";

        return std::format("{} FPS", maxFPS);
    }
}
