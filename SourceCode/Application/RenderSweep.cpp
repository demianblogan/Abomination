#include "Application/RenderSweep.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace Abomination
{
    namespace
    {
        // A step that skips one part of the Lit shader (see Renderer::LitShaderPart).
        template <Renderer::LitShaderPart Part>
        void SkipLitPart(Renderer::RenderSettings& settings)
        {
            settings.skippedLitParts |= static_cast<int>(Part);
        }

        // Lambdas without captures turn into plain function pointers, so the table is built at compile time.
        using Settings = Renderer::RenderSettings;

        // FSR 3 on, at a render scale (on a video card built into the processor its own, see GetActiveRenderScale).
        void SetFsr3(Renderer::RenderSettings& settings, float renderScale)
        {
            settings.isFsr3Enabled = true;
            Renderer::GetActiveRenderScale(settings) = renderScale;
        }

        using Part = Renderer::LitShaderPart;
        constexpr std::array Steps{
            RenderSweepStep{"parallax", "Parallax off", [](Settings& s) { s.isParallaxEnabled = false; }},
            RenderSweepStep{"ao", "Ambient occlusion off", [](Settings& s) { s.ambientOcclusion.isEnabled = false; }},
            RenderSweepStep{"reflections", "Reflections off", [](Settings& s) { s.reflections.isEnabled = false; }},
            RenderSweepStep{"water-reflection", "Water reflection off",
                            [](Settings& s) { s.reflections.isPlanarEnabled = false; }},
            RenderSweepStep{"screen-reflections", "Screen reflections off",
                            [](Settings& s) { s.reflections.isScreenSpaceEnabled = false; }},
            RenderSweepStep{"fog", "Fog off", [](Settings& s) { s.isFogEnabled = false; }},
            RenderSweepStep{"shafts", "Light shafts off", [](Settings& s) { s.shadows.areLightShaftsEnabled = false; }},
            RenderSweepStep{"sunshadow", "Sun shadows of models off", [](Settings& s) { s.shadows.isSunEnabled = false; }},
            RenderSweepStep{"flashshadow", "Flashlight shadows off", [](Settings& s) { s.shadows.isEnabled = false; }},
            RenderSweepStep{"flashmap", "Flashlight shadow map 512", [](Settings& s) { s.shadows.mapSize = 512; }},
            RenderSweepStep{"weaponshadow", "Weapon shadow off", [](Settings& s) { s.shadows.isWeaponEnabled = false; }},
            RenderSweepStep{"weaponao", "Weapon occlusion off",
                            [](Settings& s) { s.ambientOcclusion.isWeaponEnabled = false; }},
            RenderSweepStep{"specaa", "Specular anti-aliasing off",
                            [](Settings& s) { s.isSpecularAntiAliasingEnabled = false; }},
            RenderSweepStep{"eye", "Eye adaptation off", [](Settings& s) { s.eyeAdaptation.isEnabled = false; }},
            RenderSweepStep{"clouds", "Clouds off", [](Settings& s) { s.clouds.isEnabled = false; }},
            // The options at Low instead of High (see UI::ApplyGraphicsOptions): the shadow maps a quarter as large each
            // way, the clouds walked in fewer steps and computed in more parts.
            RenderSweepStep{"shadows-low", "Shadows Low (maps 512 and 1024)",
                            [](Settings& s)
                            {
                                s.shadows.mapSize = 512;
                                s.shadows.sunMapSize = 1024;
                            }},
            RenderSweepStep{"shadows-medium", "Shadows Medium (maps 1024 and 2048)",
                            [](Settings& s)
                            {
                                s.shadows.mapSize = 1024;
                                s.shadows.sunMapSize = 2048;
                            }},
            RenderSweepStep{"clouds-medium", "Clouds Medium",
                            [](Settings& s)
                            {
                                s.clouds.viewStepScale = 0.75f;
                                s.clouds.sunSteps = 5;
                                s.clouds.updateParts = 4;
                            }},
            RenderSweepStep{"clouds-low", "Clouds Low",
                            [](Settings& s)
                            {
                                s.clouds.viewStepScale = 0.5f;
                                s.clouds.sunSteps = 4;
                                s.clouds.updateParts = 4;
                            }},
            RenderSweepStep{"bloom", "Bloom off", [](Settings& s) { s.bloom.isEnabled = false; }},
            RenderSweepStep{"grade", "Color grade off", [](Settings& s) { s.colorGrade.isEnabled = false; }},
            RenderSweepStep{"film", "Vignette and grain off",
                            [](Settings& s) { s.film.isVignetteEnabled = s.film.isGrainEnabled = false; }},
            RenderSweepStep{"fxaa", "Anti-aliasing off", [](Settings& s) { s.antiAliasing = Renderer::AntiAliasing::None; }},
            RenderSweepStep{"taa", "TAA instead of FXAA", [](Settings& s) { s.antiAliasing = Renderer::AntiAliasing::TAA; }},
            RenderSweepStep{"prepass", "Depth prepass off", [](Settings& s) { s.isDepthPrepassEnabled = false; }},
            RenderSweepStep{"aberration", "Chromatic aberration at full",
                            [](Settings& s) { s.film.chromaticAberrationTest = 1.0f; }},
            RenderSweepStep{"motionblur", "Motion blur on", [](Settings& s) { s.motionBlur.isEnabled = true; }},
            RenderSweepStep{"motionblur-off", "Motion blur off", [](Settings& s) { s.motionBlur.isEnabled = false; }},
            // The color of the materials without any light: what the lighting of the Lit shader costs altogether.
            RenderSweepStep{"nolight", "No lighting (base color)",
                            [](Settings& s) { s.shadingView = Renderer::ShadingView::BaseColor; }},
            // A quarter of the pixels: if the frame gets much faster, the pixels are what costs, not the geometry.
            // The scale and the stretching this video card uses (on one built into the processor its own, see
            // Renderer::GetActiveRenderScale).
            RenderSweepStep{"half", "Half resolution", [](Settings& s) { Renderer::GetActiveRenderScale(s) = 0.5f; }},
            RenderSweepStep{"scale", "Scale 0.75 through FSR",
                            [](Settings& s)
                            {
                                Renderer::GetActiveRenderScale(s) = 0.75f;
                                Renderer::GetActiveUpscaling(s) = Renderer::Upscaling::FSR;
                            }},
            RenderSweepStep{"sharpened", "Scale 0.75 stretched and sharpened",
                            [](Settings& s)
                            {
                                Renderer::GetActiveRenderScale(s) = 0.75f;
                                Renderer::GetActiveUpscaling(s) = Renderer::Upscaling::Sharpened;
                            }},
            RenderSweepStep{"bilinear", "Scale 0.75 stretched bilinearly",
                            [](Settings& s)
                            {
                                Renderer::GetActiveRenderScale(s) = 0.75f;
                                Renderer::GetActiveUpscaling(s) = Renderer::Upscaling::Bilinear;
                            }},
            // FSR 3 at each of its presets: what it costs and what drawing fewer pixels saves (see Renderer::Fsr3).
            RenderSweepStep{"fsr3-native", "FSR 3 NATIVE AA (100%)", [](Settings& s) { SetFsr3(s, 1.0f); }},
            RenderSweepStep{"fsr3-quality", "FSR 3 QUALITY (67%)", [](Settings& s) { SetFsr3(s, 0.67f); }},
            RenderSweepStep{"fsr3-balanced", "FSR 3 BALANCED (59%)", [](Settings& s) { SetFsr3(s, 0.59f); }},
            RenderSweepStep{"fsr3-performance", "FSR 3 PERFORMANCE (50%)", [](Settings& s) { SetFsr3(s, 0.5f); }},
            RenderSweepStep{"fsr3-ultra", "FSR 3 ULTRA PERFORMANCE (33%)", [](Settings& s) { SetFsr3(s, 0.33f); }},
            // The parts of the Lit shader, each skipped alone (the picture is wrong meanwhile).
            RenderSweepStep{"lamps", "Shader: no lamps", SkipLitPart<Part::Lamps>},
            RenderSweepStep{"fires", "Shader: no fire flicker", SkipLitPart<Part::FireFlicker>},
            RenderSweepStep{"dogshadow", "Shader: no dog sun shadow", SkipLitPart<Part::SunShadow>},
            RenderSweepStep{"aoread", "Shader: no AO read", SkipLitPart<Part::AmbientOcclusion>},
            RenderSweepStep{"fogread", "Shader: no fog", SkipLitPart<Part::Fog>},
            RenderSweepStep{"lightmap", "Shader: no lightmap read", SkipLitPart<Part::Lightmap>},
            RenderSweepStep{"maps", "Shader: no normal/rough maps", SkipLitPart<Part::SurfaceMaps>},
        };
    }

    std::span<const RenderSweepStep> GetRenderSweepSteps()
    {
        return Steps;
    }

    RenderSweep::RenderSweep(const Renderer::RenderSettings& baseline, std::span<const std::string> keys)
        : m_baseline(baseline)
        , m_settings(baseline)
    {
        for (const RenderSweepStep& step : Steps)
            if (keys.empty() || std::ranges::find(keys, step.key) != keys.end())
                m_steps.push_back(&step);

        StartMeasurement(0);
    }

    void RenderSweep::StartMeasurement(std::size_t index)
    {
        // Everything on before the first step, between every two and after the last: 2 n + 1 measurements.
        m_index = index;
        m_settings = m_baseline;
        if (index % 2 == 1 && index / 2 < m_steps.size())
            m_steps[index / 2]->change(m_settings);

        m_seconds = 0.0f;
        m_frameSecondsSum = 0.0;
        m_frameCount = 0;
        m_GPUMillisecondsSum = 0.0;
        m_GPUCount = 0;
        m_passSums.clear();
    }

    void RenderSweep::FinishMeasurement()
    {
        std::vector<RenderSweepPassTime> passes;
        for (const PassSum& sum : m_passSums)
            passes.push_back({sum.name, static_cast<float>(sum.milliseconds / sum.count)});
        m_measurements.push_back(Measurement{
            .frameMilliseconds = static_cast<float>(m_frameSecondsSum / m_frameCount * 1000.0),
            .GPUMilliseconds = m_GPUCount > 0 ? static_cast<float>(m_GPUMillisecondsSum / m_GPUCount) : 0.0f,
            .passes = std::move(passes),
        });

        // Everything on after a step: the step is done, compared with the measurements on both sides of it.
        if (m_index % 2 == 0 && m_index > 0)
        {
            const Measurement& before = m_measurements[m_index - 2];
            const Measurement& step = m_measurements[m_index - 1];
            const Measurement& after = m_measurements[m_index];
            m_results.push_back(RenderSweepResult{
                .name = m_steps[m_index / 2 - 1]->name,
                .passes = step.passes,
                .frameMilliseconds = step.frameMilliseconds,
                .GPUMilliseconds = step.GPUMilliseconds,
                .baselineGPUMilliseconds = (before.GPUMilliseconds + after.GPUMilliseconds) / 2.0f,
                .baselineSpread = std::abs(after.GPUMilliseconds - before.GPUMilliseconds),
            });
        }
    }

    void RenderSweep::AddFrame(float frameSeconds, std::optional<float> GPUMilliseconds)
    {
        if (IsDone())
            return;

        m_seconds += frameSeconds;
        if (m_seconds <= SettleSeconds)
            return;

        m_frameSecondsSum += frameSeconds;
        ++m_frameCount;
        if (GPUMilliseconds.has_value())
        {
            m_GPUMillisecondsSum += *GPUMilliseconds;
            ++m_GPUCount;
        }

        if (m_seconds >= SettleSeconds + MeasureSeconds)
        {
            FinishMeasurement();
            StartMeasurement(m_index + 1);
        }
    }

    void RenderSweep::AddPassTime(std::string_view name, float milliseconds)
    {
        if (IsDone() || m_seconds <= SettleSeconds)
            return;
        // A few parts a frame: a search is quicker than a map.
        auto sum = std::ranges::find(m_passSums, name, &PassSum::name);
        if (sum == m_passSums.end())
            sum = m_passSums.insert(m_passSums.end(), PassSum{name});
        sum->milliseconds += milliseconds;
        ++sum->count;
    }

    bool RenderSweep::IsDone() const
    {
        return m_index >= m_steps.size() * 2 + 1;
    }

    std::string RenderSweep::FormatReport() const
    {
        if (m_measurements.empty())
            return "The sweep did not finish.\n";

        // Everything on, over all its measurements: the average, and the slowest and the fastest of them.
        float sum = 0.0f;
        int count = 0;
        float slowest = 0.0f;
        float fastest = 1e9f;
        float frameSum = 0.0f;
        for (std::size_t index = 0; index < m_measurements.size(); index += 2)
        {
            sum += m_measurements[index].GPUMilliseconds;
            frameSum += m_measurements[index].frameMilliseconds;
            slowest = std::max(slowest, m_measurements[index].GPUMilliseconds);
            fastest = std::min(fastest, m_measurements[index].GPUMilliseconds);
            ++count;
        }
        const float frame = frameSum / static_cast<float>(count);
        std::string report = m_description.empty() ? std::string() : m_description + "\n\n";
        report += std::format("Everything on: {:.2f} ms per frame ({:.0f} FPS), GPU {:.2f} ms (from {:.2f} to "
                                         "{:.2f} over the run)\n\n",
                                         frame, 1000.0f / frame, sum / static_cast<float>(count), fastest, slowest);
        report += std::format("{:<30} {:>9} {:>9} {:>12} {:>12}\n", "Step", "Frame ms", "GPU ms", "GPU saved ms",
                              "Uncertain by");

        // The most saved first. "Uncertain by" is how far everything on before and after the step differed.
        std::vector<RenderSweepResult> results = m_results;
        std::ranges::sort(results, [](const RenderSweepResult& a, const RenderSweepResult& b) {
            return a.baselineGPUMilliseconds - a.GPUMilliseconds > b.baselineGPUMilliseconds - b.GPUMilliseconds;
        });
        for (const RenderSweepResult& result : results)
            report += std::format("{:<30} {:>9.2f} {:>9.2f} {:>12.2f} {:>12.2f}\n", result.name, result.frameMilliseconds,
                                  result.GPUMilliseconds, result.baselineGPUMilliseconds - result.GPUMilliseconds,
                                  result.baselineSpread);

        // The parts timed in each step (the passes of FSR 3), in the order the steps ran and the parts run.
        for (const RenderSweepResult& result : m_results)
        {
            if (result.passes.empty())
                continue;
            report += std::format("\n{} (GPU ms):\n", result.name);
            float total = 0.0f;
            for (const RenderSweepPassTime& pass : result.passes)
            {
                report += std::format("  {:<28} {:>7.2f}\n", pass.name, pass.milliseconds);
                total += pass.milliseconds;
            }
            report += std::format("  {:<28} {:>7.2f}\n", "All of them", total);
        }

        return report;
    }
}
