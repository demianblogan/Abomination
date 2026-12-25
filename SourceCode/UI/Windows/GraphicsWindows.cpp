#include "UI/Windows/GraphicsWindows.h"

#include "Renderer/EyeAdaptation.h"
#include "Renderer/Light.h"
#include "Renderer/Lightmap.h"
#include "Renderer/RenderSettings.h"
#include "Renderer/RenderSystem.h"
#include "UI/UIScale.h"
#include "UI/Widgets.h"
#include "World/LevelMesh.h"
#include "World/MapLights.h"

#include <imgui.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <iterator>

namespace Abomination::UI
{
    namespace
    {
        // The first window opens for the first time at the right edge of the default window, every next one a little
        // lower and to the right, so windows opened together do not hide each other's titles.
        constexpr ImVec2 InitialPosition(900.0f, 40.0f);
        constexpr float InitialStep = 24.0f;

        // In the order of GraphicsWindow.
        constexpr const char* WindowNames[] = {"Lighting",    "Shadows",               "Sky & Fog",
                                               "Post effects", "Anti-aliasing & Scale", "Debug views"};
        static_assert(std::size(WindowNames) == static_cast<std::size_t>(GraphicsWindow::Count));

        // The sun, the sky and the light from everywhere, how corners darken, the baked light and the relief of the walls.
        void DrawLightingWindow(const GraphicsWindowsContext& context)
        {
            Renderer::RenderSettings& settings = context.settings;
            Renderer::Sun& sun = context.sun;

            // The sun of the level, moved by its angles as the map gives them: the sky shows it at once, the lightmap after
            // the next bake. The map keeps its own sun until sun_angles is changed there.
            ImGui::SeparatorText("Sun and sky");
            bool isSunMoved = DrawSlider("Sun height", sun.pitchDegrees, 0.0f, 90.0f, "%.0f deg",
                                         "Above the horizon: 90 straight overhead, low for long shadows into the windows.\n"
                                         "Bake the lightmap again to see the shadows.");
            isSunMoved |= DrawSlider("Sun turn", sun.yawDegrees, -180.0f, 180.0f, "%.0f deg",
                                     "Where the sunlight shines, as the angle of an entity on the map (0 along +X).");
            if (isSunMoved)
                sun.towardsSun = World::CalculateSunDirection(sun.pitchDegrees, sun.yawDegrees);
            DrawSlider("Sun intensity", sun.intensity, 0.0f, 10.0f, "%.1f",
                       "The light of the sun on a surface facing it: 3 lights a white surface fully.");
            DrawSlider("Sky intensity", sun.skyIntensity, 0.0f, 4.0f, "%.2f",
                       "The light of the whole sky on an open floor, baked: a surface gets as much of it as it\n"
                       "sees of the sky. Bake the lightmap again to see it.");
            DrawSlider("Ambient", settings.ambientIntensity, 0.0f, 2.0f, "%.2f",
                       "Light from everywhere, so the side away from the sun is not black. Only for the models\n"
                       "and for a level without a baked lightmap: the baked one has the light of the sky.");

            // The darkening of corners for the light from everywhere (see Renderer::AmbientOcclusion).
            ImGui::SeparatorText("Ambient occlusion");
            ImGui::Checkbox("Ambient occlusion (GTAO)", &settings.ambientOcclusion.isEnabled);
            ImGui::SetItemTooltip("Corners, creases, the gaps in the grass and the ground under the dogs get less of the\n"
                                  "light from everywhere (not of the sun and the lamps).");
            DrawSlider("Occlusion radius", settings.ambientOcclusion.radius, 0.1f, 5.0f, "%.2f m",
                       "How far around a point the surfaces that hide it are looked for: more darkens wider corners.");
            ImGui::Checkbox("Weapon occlusion", &settings.ambientOcclusion.isWeaponEnabled);
            DrawSlider("Weapon occlusion radius", settings.ambientOcclusion.weaponRadius, 0.01f, 0.5f, "%.2f m",
                       "The same for the weapon and the hands: how far the hands darken the weapon and it the hands.");
            DrawSlider("Occlusion strength", settings.ambientOcclusion.strength, 0.0f, 4.0f, "%.2f",
                       "How deep the darkening is: 0 none, 1 as measured, more deepens the half-hidden places.");

            // The world in shiny surfaces (see Renderer::ReflectionProbes).
            ImGui::SeparatorText("Reflections");
            ImGui::Checkbox("Reflection probes", &settings.reflections.isEnabled);
            ImGui::SetItemTooltip("Metal and smooth surfaces reflect the world, seen once from a few points of the level\n"
                                  "(env_reflection) when it loads and after every bake. Off: a metal reflects the light\n"
                                  "around it as one color, and nothing else reflects.");
            ImGui::Checkbox("Water reflection", &settings.reflections.isPlanarEnabled);
            ImGui::SetItemTooltip("The town mirrored in the lake, drawn again each frame at a ninth of the pixels.\n"
                                  "Off: the water reflects the probes.");
            ImGui::Checkbox("Screen reflections", &settings.reflections.isScreenSpaceEnabled);
            ImGui::SetItemTooltip("Puddles and other smooth surfaces reflect what is on the screen (the dogs, the fires, the\n"
                                  "shots), the probes where it has nothing. Needs the ambient occlusion: off with it.");

            // The bake runs on threads of its own: the game goes on, and the faces turn baked when it is done.
            ImGui::SeparatorText("Baked light");
            const World::LevelMeshStatistics& level = context.levelStatistics;
            ImGui::Text("Lightmap: %.0f%% of %d x %d, a luxel every %.0f units", level.lightmapFill * 100.0,
                        Renderer::LightmapAtlasSize, Renderer::LightmapAtlasSize, level.lightmapLuxelSize);
            ImGui::SetItemTooltip("How much of the lightmap the faces of the level take, and how far apart its luxels\n"
                                  "are on the faces (32 units = 1 m).");
            LightmapControls& lightmap = context.lightmap;
            if (lightmap.isBaking)
            {
                char label[32];
                std::snprintf(label, sizeof(label), "%.0f%%  %.0f s", lightmap.progress * 100.0f, lightmap.elapsedSeconds);
                ImGui::ProgressBar(lightmap.progress, ImVec2(ScaleToUI(160.0f), 0.0f), label);
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    lightmap.isCancelRequested = true;
            }
            else
            {
                ImGui::TextUnformatted(lightmap.isLoaded ? "Baked light: loaded" : "Baked light: none (lit without shadows)");
                if (ImGui::Button("Bake lightmap"))
                    lightmap.isBakeRequested = true;
                ImGui::SetItemTooltip("Bakes the light of the static lights and the sun into the lightmap, with\n"
                                      "shadows, and saves it next to the map. A changed map needs a new bake.");
                ImGui::SameLine();
                ImGui::Checkbox("Draft", &lightmap.isDraft);
                ImGui::SetItemTooltip("Several times faster and rougher: stepped shadow edges, grainier light, one\n"
                                      "bounce less. For moving lights and walls; bake without it to judge the light.");
            }

            // The relief of the materials with a height map.
            ImGui::SeparatorText("Surfaces");
            ImGui::Checkbox("Parallax", &settings.isParallaxEnabled);
            ImGui::SetItemTooltip("Parallax occlusion mapping of the materials with a height map (masonry):\n"
                                  "stones hide the joints behind them when seen from the side.");
            DrawSlider("Parallax depth", settings.parallaxDepthScale, 0.0f, 3.0f, "x %.2f",
                       "Times the depth of every material with a height map.");
            DrawIntSlider("Parallax steps", settings.parallaxStepCount, 4, 32,
                          "Steps into the relief: more is smoother at a grazing angle and costs more.");
        }

        // The shadows of the flashlight, of the weapon, of what moves in the sun, and the beams of the sun in the fog
        // (see Renderer::ShadowSettings).
        void DrawShadowsWindow(const GraphicsWindowsContext& context)
        {
            Renderer::ShadowSettings& shadows = context.settings.shadows;
            constexpr int ShadowMapSizes[] = {512, 1024, 2048, 4096};
            constexpr const char* ShadowMapSizeNames[] = {"512", "1024", "2048", "4096"};

            ImGui::SeparatorText("Flashlight");
            ImGui::Checkbox("Flashlight shadows", &shadows.isEnabled);
            ImGui::SetItemTooltip("The flashlight (F) throws shadows: the scene is drawn from it into a shadow map\n"
                                  "every frame it is on.");
            int sizeIndex = static_cast<int>(std::ranges::find(ShadowMapSizes, shadows.mapSize) - ShadowMapSizes);
            if (ImGui::Combo("Shadow map size", &sizeIndex, ShadowMapSizeNames, IM_ARRAYSIZE(ShadowMapSizeNames)))
                shadows.mapSize = ShadowMapSizes[sizeIndex];
            ImGui::SetItemTooltip("Pixels on a side of the shadow map: sharper shadows far away, more to draw.");
            DrawSlider("Shadow softness", shadows.softness, 0.0f, 4.0f, "%.1f texels",
                       "How far apart the reads of the soft edge are: 0 hard, more softer.");
            ImGui::Checkbox("Weapon shadow", &shadows.isWeaponEnabled);
            ImGui::SetItemTooltip("The weapon and the hands throw shadows on each other, from the light that lights\n"
                                  "them most (the sun or the brightest lamp near).");

            ImGui::SeparatorText("Sun");
            ImGui::Checkbox("Sun shadows of what moves", &shadows.isSunEnabled);
            ImGui::SetItemTooltip("The dogs and the bodies throw shadows of the sun on the ground and on each other\n"
                                  "(the shadows of the level and the trees are baked).");
            DrawSlider("Sun shadow reach", shadows.sunHalfSize, 5.0f, 60.0f, "%.0f m",
                       "The area of the sun's shadow map reaches this far on either side of its middle, in front\n"
                       "of the eyes: farther shows shadows farther away, each of them coarser.");
            int sunSizeIndex = static_cast<int>(std::ranges::find(ShadowMapSizes, shadows.sunMapSize) - ShadowMapSizes);
            if (ImGui::Combo("Sun shadow map size", &sunSizeIndex, ShadowMapSizeNames, IM_ARRAYSIZE(ShadowMapSizeNames)))
                shadows.sunMapSize = ShadowMapSizes[sunSizeIndex];

            ImGui::SeparatorText("Light shafts");
            ImGui::Checkbox("Light shafts", &shadows.areLightShaftsEnabled);
            ImGui::SetItemTooltip("The sun stands in the fog as beams through the windows, colored by the stained\n"
                                  "glass (one shadow map of the whole level, drawn when the level loads).");
            DrawSlider("Forward scattering", shadows.forwardScattering, 0.0f, 0.9f, "%.2f",
                       "How much brighter the beams are looking towards the sun: 0 the same every way.");
            DrawSlider("Light shaft strength", shadows.lightShaftStrength, 0.0f, 1.0f, "%.2f",
                       "How sharply the beams stand out: 1 the sun exactly where it shines, 0 spread evenly\n"
                       "as the probes see it (the haze in the open air stays the same).");
        }

        // The fog of the map and the volumetric clouds of the sky (see Renderer::Clouds).
        void DrawSkyAndFogWindow(const GraphicsWindowsContext& context)
        {
            Renderer::RenderSettings& settings = context.settings;

            ImGui::SeparatorText("Fog");
            ImGui::Checkbox("Fog", &settings.isFogEnabled);
            ImGui::SetItemTooltip("The fog of the map: far surfaces fade into its color; denser near the ground.");
            DrawSlider("Fog density", settings.fogDensityScale, 0.0f, 4.0f, "x %.2f",
                       "Times the density of the fog of the map.");

            ImGui::SeparatorText("Clouds");
            Renderer::CloudSettings& clouds = settings.clouds;
            ImGui::Checkbox("Clouds", &clouds.isEnabled);
            ImGui::SetItemTooltip("Volumetric clouds over the sky.");
            DrawSlider("Cloud coverage", clouds.coverage, 0.0f, 1.0f, "%.2f",
                       "How much of the sky is covered: 0 clear, 1 overcast.");
            DrawSlider("Cloud density", clouds.density, 0.1f, 4.0f, "%.2f",
                       "How dense the clouds are: more is whiter in the sun and darker in their shade.");
            DrawSlider("Wind speed", clouds.windSpeed, 0.0f, 100.0f, "%.0f m/s",
                       "How fast the clouds drift: 40 is a storm.");
            DrawSlider("Cloud height", clouds.bottomHeight, 300.0f, 5000.0f, "%.0f m",
                       "The bottom of the layer of cloud above the ground.");
            DrawSlider("Cloud thickness", clouds.thickness, 200.0f, 5000.0f, "%.0f m",
                       "How thick the layer of cloud is: thick layers make towering clouds.");
        }

        // How bright the pixels of the frame are (see Renderer::EyeAdaptation): dark on the left, bright on the right, the
        // height of a bar the share of the pixels of that brightness. Bin 0 (darker than the range) is left out: in a dark
        // room it would dwarf the rest.
        void DrawBrightnessHistogram(const Renderer::EyeAdaptation& eyeAdaptation)
        {
            const Renderer::EyeAdaptation::Histogram histogram = eyeAdaptation.ReadHistogram();
            float bars[Renderer::EyeAdaptation::BinCount - 1];
            float highest = 1.0f;
            for (int bin = 1; bin < Renderer::EyeAdaptation::BinCount; ++bin)
            {
                bars[bin - 1] = static_cast<float>(histogram[bin]);
                highest = std::max(highest, bars[bin - 1]);
            }
            char label[64];
            std::snprintf(label, sizeof(label), "%.0f .. %+.0f stops", Renderer::EyeAdaptation::MinimumStops,
                          Renderer::EyeAdaptation::MaximumStops);
            ImGui::PlotHistogram("##Histogram", bars, Renderer::EyeAdaptation::BinCount - 1, 0, label, 0.0f, highest,
                                 ScaleToUI(ImVec2(0.0f, 80.0f)));
            ImGui::SetItemTooltip("The pixels of the frame by brightness, in stops (log2 of the light): every stop to\n"
                                  "the right is twice as bright. Reading it back slows the frame down while it is open.");
            ImGui::Text("Darker than the range: %u pixels", histogram[0]);

            // What the adaptation made of it (see EyeAdaptation.comp): the average without the darkest and the brightest
            // pixels, the exposure it aims at, and the exposure it has reached so far.
            const Renderer::EyeAdaptation::State state = eyeAdaptation.ReadState();
            ImGui::Text("Average:  %+.2f stops", state.averageStops);
            ImGui::Text("Exposure: %+.2f stops (towards %+.2f)", state.adaptedStops, state.targetStops);
        }

        // What happens to the finished HDR picture: how it is fitted into the screen, the eye that adapts, the glow, the
        // mood, the blur of motion and the look of a film camera.
        void DrawPostEffectsWindow(const GraphicsWindowsContext& context)
        {
            Renderer::RenderSettings& settings = context.settings;

            // How the HDR scene is fitted into what the screen shows (see Renderer::ToneMapping and Present.frag).
            ImGui::SeparatorText("Tone mapping");
            if (ImGui::RadioButton("None", settings.toneMapping == Renderer::ToneMapping::None))
                settings.toneMapping = Renderer::ToneMapping::None;
            ImGui::SetItemTooltip("Everything brighter than 1 is cut off: a flame looks like a white wall.");
            ImGui::SameLine();
            if (ImGui::RadioButton("ACES", settings.toneMapping == Renderer::ToneMapping::ACES))
                settings.toneMapping = Renderer::ToneMapping::ACES;
            ImGui::SetItemTooltip("The filmic S-curve (Narkowicz): more contrast; bright values are pressed together,\n"
                                  "never cut off; colors more saturated.");
            ImGui::SameLine();
            if (ImGui::RadioButton("ACES (Hill)", settings.toneMapping == Renderer::ToneMapping::HillACES))
                settings.toneMapping = Renderer::ToneMapping::HillACES;
            ImGui::SetItemTooltip("ACES fitted closer to the real one: bright colors keep their hue, a little darker.");
            ImGui::SameLine();
            if (ImGui::RadioButton("AgX", settings.toneMapping == Renderer::ToneMapping::AgX))
                settings.toneMapping = Renderer::ToneMapping::AgX;
            ImGui::SetItemTooltip("Blender 4: very bright colors go to white, like a photograph of a flame;\n"
                                  "softer contrast.");
            DrawSlider("Exposure", settings.exposureStops, -4.0f, 4.0f, "%.1f stops",
                       "Brightness before tone mapping, like a camera: +1 doubles it, -1 halves it.\n"
                       "With eye adaptation on, a correction on top of what the eye chose.");

            // The exposure that follows the brightness of the frame (see Renderer::EyeAdaptation).
            Renderer::EyeAdaptationSettings& eye = settings.eyeAdaptation;
            ImGui::SeparatorText("Eye adaptation");
            ImGui::Checkbox("Eye adaptation", &eye.isEnabled);
            ImGui::SetItemTooltip("The exposure follows how bright the frame is, like the eye: the dark of the chapel\n"
                                  "gets brighter in a few seconds, the courtyard dazzles for a moment.");
            DrawSlider("Darkest ignored", eye.darkestIgnored, 0.0f, 0.9f, "%.2f",
                       "The share of the darkest pixels left out of the average: black corners do not brighten\n"
                       "the whole frame.");
            DrawSlider("Brightest ignored", eye.brightestIgnored, 0.0f, 0.9f, "%.2f",
                       "The share of the brightest pixels left out of the average: a torch or a window does not\n"
                       "darken the whole frame.");
            DrawSlider("Reference brightness", eye.referenceStops, -12.0f, 0.0f, "%.1f stops",
                       "The average brightness of a frame that keeps the exposure at 0: the sunny courtyard.\n"
                       "See Average under Brightness of the frame.");
            DrawSlider("Strength", eye.strength, 0.0f, 1.0f, "%.2f",
                       "How much of the difference from the reference brightness is made up: 1 makes a dark\n"
                       "hall as bright as the courtyard, 0 leaves it as it is.");
            DrawSlider("Lowest exposure", eye.minimumStops, -8.0f, 0.0f, "%.1f stops",
                       "The darkest the eye may make the frame (in a very bright place).");
            DrawSlider("Highest exposure", eye.maximumStops, 0.0f, 12.0f, "%.1f stops",
                       "The brightest the eye may make the frame: a dark room stays darker than day.");
            DrawSlider("Speed into light", eye.speedToLight, 0.1f, 10.0f, "%.1f",
                       "How fast the eye follows when the frame gets brighter: 1 covers 63% of the way in a second.");
            DrawSlider("Speed into darkness", eye.speedToDark, 0.1f, 10.0f, "%.1f",
                       "How fast the eye follows when the frame gets darker: 1 covers 63% of the way in a second.");
            if (context.eyeAdaptation != nullptr && ImGui::TreeNode("Brightness of the frame"))
            {
                DrawBrightnessHistogram(*context.eyeAdaptation);
                ImGui::TreePop();
            }

            // The glow around bright light (see Renderer::Bloom).
            ImGui::SeparatorText("Bloom");
            ImGui::Checkbox("Bloom", &settings.bloom.isEnabled);
            ImGui::SetItemTooltip("A glow around bright light: flames, the sun in the windows.");
            DrawSlider("Bloom strength", settings.bloom.strength, 0.0f, 0.3f, "%.3f",
                       "How much of the glow is mixed into the picture: more is a dreamy haze.");

            // The color grade of the picture (see Renderer::ColorGrade), changed live and saved into the grade file of the
            // episode by its own button.
            ImGui::SeparatorText("Color grade");
            Renderer::ColorGrade& grade = settings.colorGrade.grade;
            ImGui::Checkbox("Color grade", &settings.colorGrade.isEnabled);
            ImGui::SetItemTooltip("The mood of the picture: the grade of the episode (Assets/ColorGrades).");
            DrawSlider("Temperature", grade.temperature, -1.0f, 1.0f, "%.2f", "-1 colder (blue), 1 warmer (orange).");
            DrawSlider("Tint", grade.tint, -1.0f, 1.0f, "%.2f", "-1 more magenta, 1 greener.");
            DrawSlider("Contrast", grade.contrast, 0.5f, 1.5f, "%.2f", "The darks and the lights pushed apart.");
            DrawSlider("Saturation", grade.saturation, 0.0f, 1.5f, "%.2f", "0 grey, 1 as it is, more colorful.");
            ImGui::ColorEdit3("Shadows color", &grade.shadowsColor.x);
            DrawSlider("Shadows strength", grade.shadowsStrength, 0.0f, 1.0f, "%.2f",
                       "How far the darks are moved towards their color (grey moves nothing).");
            ImGui::ColorEdit3("Highlights color", &grade.highlightsColor.x);
            DrawSlider("Highlights strength", grade.highlightsStrength, 0.0f, 1.0f, "%.2f",
                       "How far the lights are moved towards their color (grey moves nothing).");
            DrawSlider("Fade", grade.fade, 0.0f, 0.3f, "%.2f", "The darkest black becomes this grey, like an old print.");
            if (ImGui::Button("Neutral grade"))
                grade = Renderer::ColorGrade();
            ImGui::SameLine();
            if (ImGui::Button("Save grade"))
                context.saveRequests.colorGrade = true;
            ImGui::SetItemTooltip("Writes the grade into the grade file of the episode (Assets/ColorGrades), so the\n"
                                  "episode starts with it.");

            // Camera motion blur (see Renderer::MotionBlur).
            ImGui::SeparatorText("Motion blur");
            Renderer::MotionBlurSettings& motionBlur = settings.motionBlur;
            ImGui::Checkbox("Motion blur", &motionBlur.isEnabled);
            ImGui::SetItemTooltip("What turning and running move across the screen, smeared along its way.\n"
                                  "Only the motion of the camera; not the weapon in the hands.");
            if (motionBlur.isEnabled)
            {
                DrawSlider("Blur strength", motionBlur.strength, 0.1f, 1.0f, "%.2f",
                           "How much of the motion of a frame is smeared (0.5: a shutter open half the frame).");
                DrawSlider("Longest blur", motionBlur.maxLengthInPixels, 4.0f, 64.0f, "%.0f px",
                           "The longest smear in pixels of the scene: a fast turn smears no further.");
            }

            // The look of a film camera (see Renderer::FilmSettings).
            ImGui::SeparatorText("Film");
            ImGui::Checkbox("Vignette", &settings.film.isVignetteEnabled);
            ImGui::SetItemTooltip("The picture darkens towards its corners, as through a camera lens.");
            DrawSlider("Vignette strength", settings.film.vignetteStrength, 0.0f, 1.0f, "%.2f",
                       "How much darker the corners are: 0.3 is 30%.");
            ImGui::Checkbox("Film grain", &settings.film.isGrainEnabled);
            ImGui::SetItemTooltip("A fine noise, new every frame, as the grain of a film.");
            DrawSlider("Grain strength", settings.film.grainStrength, 0.0f, 0.2f, "%.3f",
                       "How far a pixel moves up or down, of the whole range of the screen.");
            ImGui::Checkbox("Chromatic aberration", &settings.film.isChromaticAberrationEnabled);
            ImGui::SetItemTooltip("After a blow the colors come apart towards the edges for a moment.");
            DrawSlider("Aberration strength", settings.film.chromaticAberrationStrength, 0.0f, 0.06f, "%.3f",
                       "How far red and blue are apart at the corners after the strongest blow, of the screen.");
            DrawSlider("Aberration test", settings.film.chromaticAberrationTest, 0.0f, 1.0f, "%.2f",
                       "Split the colors all the time, as after a blow this strong: to see it without being hit.");
        }

        // How the stairs of the edges and the flicker of highlights are smoothed, and how large the scene is drawn.
        void DrawAntiAliasingAndScaleWindow(const GraphicsWindowsContext& context)
        {
            Renderer::RenderSettings& settings = context.settings;

            // Two radio buttons for one setting: RadioButton(label, isActive) shows which one is chosen and returns true
            // when it is clicked (see Renderer::AntiAliasing).
            ImGui::SeparatorText("Anti-aliasing");
            if (ImGui::RadioButton("Off", settings.antiAliasing == Renderer::AntiAliasing::None))
                settings.antiAliasing = Renderer::AntiAliasing::None;
            ImGui::SetItemTooltip("Every edge a stair of pixels.");
            ImGui::SameLine();
            if (ImGui::RadioButton("FXAA", settings.antiAliasing == Renderer::AntiAliasing::FXAA))
                settings.antiAliasing = Renderer::AntiAliasing::FXAA;
            ImGui::SetItemTooltip("Edges found in the finished picture and blended across: one cheap pass.");
            ImGui::SameLine();
            if (ImGui::RadioButton("TAA", settings.antiAliasing == Renderer::AntiAliasing::TAA))
                settings.antiAliasing = Renderer::AntiAliasing::TAA;
            ImGui::SetItemTooltip("The camera jittered by a fraction of a pixel, the frames blended over time,\n"
                                  "then sharpened.");
            ImGui::Checkbox("Specular anti-aliasing", &settings.isSpecularAntiAliasingEnabled);
            ImGui::SetItemTooltip("Widens highlights where the surface turns fast from pixel to pixel,\n"
                                  "so they do not flicker when the camera moves.");

            // The scene drawn smaller and stretched over the screen (see Renderer::Upscaling).
            ImGui::SeparatorText("Render scale");
            DrawSlider(settings.isIntegratedGPU ? "Render scale (built-in GPU)" : "Render scale",
                       Renderer::GetActiveRenderScale(settings), 0.5f, 1.0f, "x %.2f",
                       "The scene is drawn this much smaller along each side and stretched over the screen:\n"
                       "fewer pixels to light (0.75: 56%), a little softer picture. Not the game interface.\n"
                       "A video card built into the processor has a scale of its own, 0.75 at first.");
            Renderer::Upscaling& upscaling = Renderer::GetActiveUpscaling(settings);
            if (ImGui::RadioButton("Bilinear", upscaling == Renderer::Upscaling::Bilinear))
                upscaling = Renderer::Upscaling::Bilinear;
            ImGui::SetItemTooltip("The smaller scene stretched smoothly: soft, the stairs of the edges larger.");
            ImGui::SameLine();
            if (ImGui::RadioButton("FSR", upscaling == Renderer::Upscaling::FSR))
                upscaling = Renderer::Upscaling::FSR;
            ImGui::SetItemTooltip("AMD FidelityFX Super Resolution 1: stretched along the edges, then sharpened.\n"
                                  "Only below the render scale of 1.");
            ImGui::SameLine();
            if (ImGui::RadioButton("Sharpened", upscaling == Renderer::Upscaling::Sharpened))
                upscaling = Renderer::Upscaling::Sharpened;
            ImGui::SetItemTooltip("Stretched smoothly, then sharpened as FSR sharpens: cheaper than FSR, a little softer.\n"
                                  "Only below the render scale of 1.");
            if (upscaling != Renderer::Upscaling::Bilinear)
                DrawSlider("FSR sharpness", settings.fsrSharpnessStops, 0.0f, 2.0f, "%.1f stops",
                           "Stops below the sharpest (0): every stop half as sharp.");
        }

        // What helps to look into the picture: wireframe, the axes, where the lights are, one property of the surfaces
        // at a time, what the last frame drew and what the level is made of; and the button that loads the map again.
        void DrawDebugViewsWindow(const GraphicsWindowsContext& context)
        {
            Renderer::RenderSettings& settings = context.settings;

            ImGui::SeparatorText("Scene");
            if (ImGui::RadioButton("Solid", !settings.isWireframeEnabled))
                settings.isWireframeEnabled = false;
            ImGui::SameLine();
            if (ImGui::RadioButton("Wireframe", settings.isWireframeEnabled))
                settings.isWireframeEnabled = true;
            ImGui::Checkbox("Depth prepass", &settings.isDepthPrepassEnabled);
            ImGui::SetItemTooltip("The depth of the opaque world drawn first, so every pixel is lit only once:\n"
                                  "the faces hidden behind others are never lit. Off in wireframe.");
            ImGui::Checkbox("FSR 3", &settings.isFsr3Enabled);
            ImGui::SetItemTooltip("FSR 3.1.6 in place of the anti-aliasing and the stretching of Present,\n"
                                  "at the render scale above (down to a third). The option UPSCALING sets it.");
            ImGui::Checkbox("Smooth textures", &settings.areTexturesSmoothed);
            ImGui::SetItemTooltip("The square texels of the colors blended. The option TEXTURE SMOOTHING sets it.");
            ImGui::Checkbox("World axes", &settings.areWorldAxesVisible);
            ImGui::SetItemTooltip("Arrows along X (red), Y (green, up) and Z (blue) from the origin of the world,\n"
                                  "1 m long, drawn over everything.");
            ImGui::Checkbox("Lights", &settings.areLightsVisible);
            ImGui::SetItemTooltip("Every light in its color: a star where it is (over everything) and where its light\n"
                                  "ends: three circles of its range, or the cone of a spot light.");

            // What the Lit shader shows (see Renderer::ShadingView) and a preview of the sun of the level.
            ImGui::SeparatorText("Shading");
            constexpr const char* ShadingViewNames[] = {"Final",     "Base color", "Normals",        "Roughness",
                                                          "Metalness", "Height",     "Lightmap luxels",
                                                          "Fire layers", "Light only", "Ambient occlusion",
                                                          "Broken numbers (NaN)"};
            int shadingView = static_cast<int>(settings.shadingView);
            if (ImGui::Combo("View", &shadingView, ShadingViewNames, IM_ARRAYSIZE(ShadingViewNames)))
                settings.shadingView = static_cast<Renderer::ShadingView>(shadingView);
            ImGui::SetItemTooltip("Final: the lit picture. The others show one property of the surfaces, without light:\n"
                                  "normals as colors (red right, green up, blue towards the camera), roughness and\n"
                                  "metalness as gray (black 0, white 1), the height of parallax as gray (white high).\n"
                                  "Fire layers: the light of the fires that flicker on every face, the first fire red,\n"
                                  "the second green, the third blue, the fourth yellow.\n"
                                  "Light only: all the light on white matte surfaces, without textures: how much\n"
                                  "arrives where.\n"
                                  "Ambient occlusion: how open every pixel is to the light from everywhere (white open).\n"
                                  "Broken numbers: pixels whose light could not be computed (NaN) in magenta.");
            DrawSlider("Sun preview", settings.sunPreview, 0.0f, 2.0f, "x %.2f",
                       "The sun of the map lighting the level directly, without shadows (also through roofs):\n"
                       "to look at its direction and color. Its real light comes with the lightmaps.");

            ImGui::SeparatorText("Last frame");
            ImGui::Text("Draw calls: %d", context.statistics.drawCallCount);
            ImGui::SetItemTooltip("One per drawn mesh. Many small draws cost more than a few large ones.");
            ImGui::Text("Triangles:  %d", context.statistics.triangleCount);

            ImGui::SeparatorText("Level");
            ImGui::Text("Brushes:   %d", context.levelStatistics.brushCount);
            ImGui::Text("Faces:     %d", context.levelStatistics.faceCount);
            ImGui::Text("Triangles: %d", context.levelStatistics.triangleCount);

            // Loads the map file next to the executable again. After saving the map in TrenchBroom, building the CopyAssets
            // target copies it there without closing the game (the executable itself cannot be rebuilt while it runs).
            if (ImGui::Button("Reload"))
                context.isLevelReloadRequested = true;
            ImGui::SetItemTooltip("Loads the map again.\n"
                                  "Build the CopyAssets target first to copy a map saved in TrenchBroom.");
        }

        // In the order of GraphicsWindow, like the names.
        using DrawWindowFunction = void (*)(const GraphicsWindowsContext&);
        constexpr DrawWindowFunction DrawWindowFunctions[] = {DrawLightingWindow, DrawShadowsWindow, DrawSkyAndFogWindow,
                                                              DrawPostEffectsWindow, DrawAntiAliasingAndScaleWindow,
                                                              DrawDebugViewsWindow};
        static_assert(std::size(DrawWindowFunctions) == std::size(WindowNames));
    }

    const char* GetGraphicsWindowName(GraphicsWindow window)
    {
        return WindowNames[static_cast<std::size_t>(window)];
    }

    void DrawGraphicsWindows(GraphicsWindowFlags& isOpen, const GraphicsWindowsContext& context)
    {
        for (std::size_t index = 0; index < isOpen.size(); ++index)
        {
            if (!isOpen[index])
                continue;

            const float step = InitialStep * static_cast<float>(index);
            ImGui::SetNextWindowPos(ScaleToUI(ImVec2(InitialPosition.x + step, InitialPosition.y + step)),
                                    ImGuiCond_FirstUseEver);
            // Begin() returns false while the window is collapsed; End() is called either way.
            if (ImGui::Begin(WindowNames[index], &isOpen[index]))
            {
                DrawWindowFunctions[index](context);

                // One file keeps the settings of all the windows, so every window but the debug views saves it.
                if (static_cast<GraphicsWindow>(index) != GraphicsWindow::DebugViews)
                    DrawSaveButton("Save graphics", context.saveRequests.graphics,
                                   "Writes the settings of all the Graphics windows (Assets/Settings/Graphics.settings), so\n"
                                   "the game starts with them. Not the debug views; the color grade has its own button.");
            }
            ImGui::End();
        }
    }
}
