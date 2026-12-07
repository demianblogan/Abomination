#include "Application/RenderSweep.h"

#include <algorithm>
#include <array>
#include <format>

namespace Abomination
{
    namespace
    {
        void ChangeNothing(Renderer::RenderSettings&) {}

        // A step that skips one part of the Lit shader (see Renderer::LitShaderPart).
        template <Renderer::LitShaderPart Part>
        void SkipLitPart(Renderer::RenderSettings& settings)
        {
            settings.skippedLitParts |= static_cast<int>(Part);
        }

        // Lambdas without captures turn into plain function pointers, so the table is built at compile time.
        constexpr std::array Steps{
            RenderSweepStep{"Everything on", ChangeNothing},
            RenderSweepStep{"Parallax off", [](Renderer::RenderSettings& s) { s.isParallaxEnabled = false; }},
            RenderSweepStep{"Ambient occlusion off", [](Renderer::RenderSettings& s) { s.ambientOcclusion.isEnabled = false; }},
            RenderSweepStep{"Fog off", [](Renderer::RenderSettings& s) { s.isFogEnabled = false; }},
            RenderSweepStep{"Light shafts off", [](Renderer::RenderSettings& s) { s.shadows.areLightShaftsEnabled = false; }},
            RenderSweepStep{"Sun shadows of models off", [](Renderer::RenderSettings& s) { s.shadows.isSunEnabled = false; }},
            RenderSweepStep{"Flashlight shadows off", [](Renderer::RenderSettings& s) { s.shadows.isEnabled = false; }},
            RenderSweepStep{"Flashlight shadow map 1024", [](Renderer::RenderSettings& s) { s.shadows.mapSize = 1024; }},
            RenderSweepStep{"Specular anti-aliasing off",
                            [](Renderer::RenderSettings& s) { s.isSpecularAntiAliasingEnabled = false; }},
            RenderSweepStep{"Eye adaptation off", [](Renderer::RenderSettings& s) { s.eyeAdaptation.isEnabled = false; }},
            // The color of the materials without any light: what the lighting of the Lit shader costs altogether.
            RenderSweepStep{"No lighting (base color)",
                            [](Renderer::RenderSettings& s) { s.shadingView = Renderer::ShadingView::BaseColor; }},
            // A quarter of the pixels: if the frame gets much faster, the pixels are what costs, not the geometry.
            RenderSweepStep{"Half resolution", [](Renderer::RenderSettings& s) { s.renderScale = 0.5f; }},
            // The parts of the Lit shader, each skipped alone (the picture is wrong meanwhile).
            RenderSweepStep{"Shader: no lamps", SkipLitPart<Renderer::LitShaderPart::Lamps>},
            RenderSweepStep{"Shader: no fire flicker", SkipLitPart<Renderer::LitShaderPart::FireFlicker>},
            RenderSweepStep{"Shader: no dog sun shadow", SkipLitPart<Renderer::LitShaderPart::SunShadow>},
            RenderSweepStep{"Shader: no AO read", SkipLitPart<Renderer::LitShaderPart::AmbientOcclusion>},
            RenderSweepStep{"Shader: no fog", SkipLitPart<Renderer::LitShaderPart::Fog>},
            RenderSweepStep{"Shader: no lightmap read", SkipLitPart<Renderer::LitShaderPart::Lightmap>},
            RenderSweepStep{"Shader: no normal/rough maps", SkipLitPart<Renderer::LitShaderPart::SurfaceMaps>},
            RenderSweepStep{"Everything on again", ChangeNothing},
        };
    }

    std::span<const RenderSweepStep> GetRenderSweepSteps()
    {
        return Steps;
    }

    RenderSweep::RenderSweep(const Renderer::RenderSettings& baseline)
        : m_baseline(baseline)
        , m_settings(baseline)
    {
        StartStep(0);
    }

    void RenderSweep::StartStep(std::size_t step)
    {
        m_step = step;
        m_settings = m_baseline;
        if (step < Steps.size())
            Steps[step].change(m_settings);

        m_stepSeconds = 0.0f;
        m_frameSecondsSum = 0.0;
        m_frameCount = 0;
        m_GPUMillisecondsSum = 0.0;
        m_GPUCount = 0;
    }

    void RenderSweep::AddFrame(float frameSeconds, std::optional<float> GPUMilliseconds)
    {
        if (IsDone())
            return;

        m_stepSeconds += frameSeconds;
        if (m_stepSeconds <= SettleSeconds)
            return;

        m_frameSecondsSum += frameSeconds;
        ++m_frameCount;
        if (GPUMilliseconds.has_value())
        {
            m_GPUMillisecondsSum += *GPUMilliseconds;
            ++m_GPUCount;
        }

        if (m_stepSeconds >= SettleSeconds + MeasureSeconds)
        {
            m_results.push_back(RenderSweepResult{
                .name = Steps[m_step].name,
                .frameMilliseconds = static_cast<float>(m_frameSecondsSum / m_frameCount * 1000.0),
                .GPUMilliseconds = m_GPUCount > 0 ? static_cast<float>(m_GPUMillisecondsSum / m_GPUCount) : 0.0f,
            });
            StartStep(m_step + 1);
        }
    }

    bool RenderSweep::IsDone() const
    {
        return m_step >= Steps.size();
    }

    std::string RenderSweep::FormatReport() const
    {
        if (m_results.size() < 2)
            return "The sweep did not finish.\n";

        // Everything on: the average of the first and the last step, and how far apart they are (the drift of the run).
        const RenderSweepResult& first = m_results.front();
        const RenderSweepResult& last = m_results.back();
        const float baselineGPU = (first.GPUMilliseconds + last.GPUMilliseconds) / 2.0f;
        const float baselineFrame = (first.frameMilliseconds + last.frameMilliseconds) / 2.0f;

        std::string report = std::format("Everything on: {:.2f} ms per frame ({:.0f} FPS), GPU {:.2f} ms\n", baselineFrame,
                                         1000.0f / baselineFrame, baselineGPU);
        report += std::format("Drift between the first and the last measurement: GPU {:+.2f} ms (smaller savings mean "
                              "nothing)\n\n",
                              last.GPUMilliseconds - first.GPUMilliseconds);
        report += std::format("{:<30} {:>9} {:>9} {:>12}\n", "Step", "Frame ms", "GPU ms", "GPU saved ms");

        // The steps between the two baselines, the most saved first.
        std::vector<RenderSweepResult> steps(m_results.begin() + 1, m_results.end() - 1);
        std::ranges::sort(steps, [](const RenderSweepResult& a, const RenderSweepResult& b) {
            return a.GPUMilliseconds < b.GPUMilliseconds;
        });
        for (const RenderSweepResult& step : steps)
            report += std::format("{:<30} {:>9.2f} {:>9.2f} {:>12.2f}\n", step.name, step.frameMilliseconds,
                                  step.GPUMilliseconds, baselineGPU - step.GPUMilliseconds);

        return report;
    }
}
