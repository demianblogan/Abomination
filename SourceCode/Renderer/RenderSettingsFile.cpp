#include "Renderer/RenderSettingsFile.h"

#include "Core/Files/SettingsFile.h"
#include "Renderer/RenderSettings.h"

#include <array>
#include <string_view>

namespace Abomination::Renderer
{
    namespace
    {
        // The names of the choices in the file, in the order of the values of their enums (0, 1, 2, ...).
        constexpr std::array<std::string_view, 4> ToneMappingNames = {"none", "aces", "aces_hill", "agx"};
        constexpr std::array<std::string_view, 3> AntiAliasingNames = {"none", "fxaa", "taa"};
        constexpr std::array<std::string_view, 3> UpscalingNames = {"bilinear", "fsr", "sharpened"};
    }

    float& GetActiveRenderScale(RenderSettings& settings) noexcept
    {
        return settings.isIntegratedGPU ? settings.integratedRenderScale : settings.renderScale;
    }

    float GetActiveRenderScale(const RenderSettings& settings) noexcept
    {
        return settings.isIntegratedGPU ? settings.integratedRenderScale : settings.renderScale;
    }

    Upscaling& GetActiveUpscaling(RenderSettings& settings) noexcept
    {
        return settings.isIntegratedGPU ? settings.integratedUpscaling : settings.upscaling;
    }

    Upscaling GetActiveUpscaling(const RenderSettings& settings) noexcept
    {
        return settings.isIntegratedGPU ? settings.integratedUpscaling : settings.upscaling;
    }

    void BindRenderSettings(Core::SettingsFile& file, RenderSettings& settings)
    {
        // Lighting.
        file.Bind("ambient_intensity", settings.ambientIntensity);
        AmbientOcclusionSettings& occlusion = settings.ambientOcclusion;
        file.Bind("ambient_occlusion.enabled", occlusion.isEnabled);
        file.Bind("ambient_occlusion.radius", occlusion.radius);
        file.Bind("ambient_occlusion.weapon_enabled", occlusion.isWeaponEnabled);
        file.Bind("ambient_occlusion.weapon_radius", occlusion.weaponRadius);
        file.Bind("ambient_occlusion.strength", occlusion.strength);
        file.Bind("reflections.enabled", settings.reflections.isEnabled);
        file.Bind("reflections.planar", settings.reflections.isPlanarEnabled);
        file.Bind("reflections.screen_space", settings.reflections.isScreenSpaceEnabled);
        file.Bind("parallax.enabled", settings.isParallaxEnabled);
        file.Bind("parallax.depth_scale", settings.parallaxDepthScale);
        file.Bind("parallax.step_count", settings.parallaxStepCount);

        // Shadows.
        ShadowSettings& shadows = settings.shadows;
        file.Bind("shadows.flashlight_enabled", shadows.isEnabled);
        file.Bind("shadows.flashlight_map_size", shadows.mapSize);
        file.Bind("shadows.softness", shadows.softness);
        file.Bind("shadows.weapon_enabled", shadows.isWeaponEnabled);
        file.Bind("shadows.sun_enabled", shadows.isSunEnabled);
        file.Bind("shadows.sun_half_size", shadows.sunHalfSize);
        file.Bind("shadows.sun_map_size", shadows.sunMapSize);
        file.Bind("shadows.light_shafts_enabled", shadows.areLightShaftsEnabled);
        file.Bind("shadows.forward_scattering", shadows.forwardScattering);
        file.Bind("shadows.light_shaft_strength", shadows.lightShaftStrength);

        // Sky and fog.
        file.Bind("fog.enabled", settings.isFogEnabled);
        file.Bind("fog.density_scale", settings.fogDensityScale);
        CloudSettings& clouds = settings.clouds;
        file.Bind("clouds.enabled", clouds.isEnabled);
        file.Bind("clouds.coverage", clouds.coverage);
        file.Bind("clouds.density", clouds.density);
        file.Bind("clouds.wind_speed", clouds.windSpeed);
        file.Bind("clouds.bottom_height", clouds.bottomHeight);
        file.Bind("clouds.thickness", clouds.thickness);

        // Post effects.
        file.Bind("tone_mapping", settings.toneMapping, ToneMappingNames);
        file.Bind("exposure_stops", settings.exposureStops);
        EyeAdaptationSettings& eye = settings.eyeAdaptation;
        file.Bind("eye_adaptation.enabled", eye.isEnabled);
        file.Bind("eye_adaptation.darkest_ignored", eye.darkestIgnored);
        file.Bind("eye_adaptation.brightest_ignored", eye.brightestIgnored);
        file.Bind("eye_adaptation.reference_stops", eye.referenceStops);
        file.Bind("eye_adaptation.strength", eye.strength);
        file.Bind("eye_adaptation.minimum_stops", eye.minimumStops);
        file.Bind("eye_adaptation.maximum_stops", eye.maximumStops);
        file.Bind("eye_adaptation.speed_to_light", eye.speedToLight);
        file.Bind("eye_adaptation.speed_to_dark", eye.speedToDark);
        file.Bind("bloom.enabled", settings.bloom.isEnabled);
        file.Bind("bloom.strength", settings.bloom.strength);
        file.Bind("color_grade.enabled", settings.colorGrade.isEnabled);
        file.Bind("motion_blur.enabled", settings.motionBlur.isEnabled);
        file.Bind("motion_blur.strength", settings.motionBlur.strength);
        file.Bind("motion_blur.max_length", settings.motionBlur.maxLengthInPixels);
        FilmSettings& film = settings.film;
        file.Bind("film.vignette_enabled", film.isVignetteEnabled);
        file.Bind("film.vignette_strength", film.vignetteStrength);
        file.Bind("film.grain_enabled", film.isGrainEnabled);
        file.Bind("film.grain_strength", film.grainStrength);
        file.Bind("film.chromatic_aberration_enabled", film.isChromaticAberrationEnabled);
        file.Bind("film.chromatic_aberration_strength", film.chromaticAberrationStrength);

        // Anti-aliasing and scale.
        file.Bind("anti_aliasing", settings.antiAliasing, AntiAliasingNames);
        file.Bind("specular_anti_aliasing", settings.isSpecularAntiAliasingEnabled);
        file.Bind("depth_prepass", settings.isDepthPrepassEnabled);
        file.Bind("render_scale", settings.renderScale);
        file.Bind("render_scale_integrated", settings.integratedRenderScale);
        file.Bind("upscaling", settings.upscaling, UpscalingNames);
        file.Bind("upscaling_integrated", settings.integratedUpscaling, UpscalingNames);
        file.Bind("fsr_sharpness_stops", settings.fsrSharpnessStops);
    }
}
