#pragma once

#include "Renderer/ColorGrade.h"

namespace Abomination::Renderer
{
    // How the HDR scene (linear values from 0 to far above 1) is fitted into the 0..1 the screen can show, in the Present
    // pass (see Present.frag). The numbers are the ones the shader compares uniToneMapping with.
    enum class ToneMapping
    {
        // Everything above 1 is cut off: a flame and a white wall look the same. For comparison.
        None = 0,

        // The ACES filmic curve (as approximated by Krzysztof Narkowicz): dark values almost unchanged, bright ones
        // pressed together more and more, never cut off. Used by films and many games.
        ACES = 1,

        // ACES as fitted by Stephen Hill: closer to the real one; bright colors keep their hue, a little darker overall.
        HillACES = 2,

        // AgX (the default of Blender 4): very bright colors go to white instead of staying saturated, like a photograph
        // of a flame.
        AgX = 3,
    };

    // What the Lit shader shows: the lit picture, or one property of the surfaces, to check a material. The numbers are the
    // ones Lit.frag compares uniShadingView with.
    enum class ShadingView
    {
        Final = 0,

        // The color of the material (its map times its factor), without light.
        BaseColor = 1,

        // The direction every pixel faces, after the normal map, in the coordinates of the camera: red = right,
        // green = up, blue = towards the camera, each from -1..1 shown as 0..1.
        Normals = 2,

        // Roughness and metalness as gray: black 0, white 1.
        Roughness = 3,
        Metalness = 4,

        // The height of parallax occlusion mapping as gray: white high, black low (flat white without a height map).
        Height = 5,

        // The luxels of the lightmap as a checkerboard on the faces of the level: how finely it is lit.
        LightmapLuxels = 6,

        // The light of the four fires of every face of the level (see Baking::BakedFires), each in its own color: red the
        // first, green the second, blue the third, yellow the fourth. Where they mix, several fires flicker together.
        FireLayers = 7,

        // All the light (baked, lamps, probes) on surfaces made white and matte, without textures, emission and fog: how
        // much light arrives where, which dark textures would hide. Shown with exposure and tone mapping like the game.
        LightOnly = 8,

        // The ambient occlusion of the frame (see Renderer::AmbientOcclusion) as gray: white open, black a deep corner.
        // Black-and-white flat where it is off.
        AmbientOcclusion = 9,

        // The pixels whose color is a broken number (NaN or infinity) in magenta, the rest dimmed: what made flickering
        // rectangles on some video cards (see the end of Lit.frag; elsewhere such pixels are drawn black).
        NotANumber = 10,
    };

    // Parts of the Lit shader that can be skipped to measure what each costs (the render sweep, see
    // Application/RenderSweep.h): bits of RenderSettings::skippedLitParts, the same numbers as the Skip constants of
    // Lit.frag. The picture is wrong without them; the game skips none.
    enum class LitShaderPart
    {
        Lamps = 1,
        FireFlicker = 2,
        SunShadow = 4,
        AmbientOcclusion = 8,
        Fog = 16,
        Lightmap = 32,
        SurfaceMaps = 64,
    };

    // The world reflected in shiny surfaces (see Renderer::ReflectionProbes).
    struct ReflectionSettings
    {
        // On or off: off, a metal reflects the light around it as before, and a stone nothing.
        bool isEnabled = true;

        // The world mirrored in the water (see Renderer::PlanarReflection): off, the water reflects the probes only.
        bool isPlanarEnabled = true;

        // What smooth surfaces (puddles, blood) reflect found on the screen itself (see Renderer::ScreenReflections),
        // where it has it; the probes elsewhere. Needs the ambient occlusion on: the rays walk over its depth.
        bool isScreenSpaceEnabled = true;

        bool operator==(const ReflectionSettings&) const = default;
    };

    // The darkening of corners and creases for the light that comes from everywhere (see Renderer::AmbientOcclusion).
    struct AmbientOcclusionSettings
    {
        // On or off. Computed in half the pixels of the scene each way: in all of them, with more directions, it cost
        // twice as much and looked the same.
        bool isEnabled = true;

        // How far around a point the surfaces that hide the sky from it are looked for (meters): more darkens wider
        // corners, less only the creases.
        float radius = 1.0f;

        // The same for the weapon in the hands, which has an occlusion of its own (see Application::Render): the gap
        // between the fingers and the stock is a centimeter or two, and a radius of a meter would darken all of it.
        float weaponRadius = 0.1f;

        // Whether the weapon has that occlusion of its own (it darkens only the light from everywhere in its creases).
        bool isWeaponEnabled = true;

        // How deep the darkening is: how open a pixel is, to this power. 0 none, 1 as GTAO measures it, more deepens the
        // half-hidden places much more than the open ones (0.8 open becomes 0.64 at 2, 0.5 becomes 0.25): the gaps
        // between the blades of grass in the shade turn into dark outlines.
        float strength = 1.0f;

        bool operator==(const AmbientOcclusionSettings&) const = default;
    };

    // The volumetric clouds of the sky (see Renderer::Clouds).
    struct CloudSettings
    {
        // Off: a clear sky.
        bool isEnabled = true;

        // How much of the sky is covered (0 none, 1 all; the weather map adds more here and less there) and how dense
        // the clouds are (more: whiter in the sun, darker in their shade).
        float coverage = 0.75f;
        float density = 1.2f;

        // How fast the wind carries the clouds (meters a second): 40 is a storm.
        float windSpeed = 40.0f;

        // The layer of cloud: its bottom above the ground and how thick it is (meters).
        float bottomHeight = 1500.0f;
        float thickness = 2000.0f;

        // The quality: the share of the steps of the walk through the layer taken (0.5: half as many, each twice as long),
        // the steps towards the sun, and in how many parts the map is computed, one a frame (2 or 4, see Clouds::Update).
        // Until 0.6 an option of the player; 1, 6 and 2 look the same, in motion too, and cost 2 ms more on the Intel laptop.
        float viewStepScale = 0.5f;
        int sunSteps = 4;
        int updateParts = 4;

        bool operator==(const CloudSettings&) const = default;
    };

    // How the scene is drawn. Changed from the debug overlay (Renderer in the menu bar); later also by the options menu.
    // The shadows of the light that throws them every frame, the flashlight (see Renderer/ShadowMap.h).
    struct ShadowSettings
    {
        // Off: the flashlight lights through everything, as the other dynamic lights.
        bool isEnabled = true;

        // Pixels on a side of the shadow map: more makes sharper edges far away and costs more memory and drawing. 1024 is
        // enough for the 9 m of the flashlight; 2048 cost 1.3 ms more of the GPU of a laptop in the nave (the render sweep).
        int mapSize = 1024;

        // How far apart the reads of the soft edge are spread (texels of the shadow map): 0 is the 2 x 2 blend of the GPU
        // alone, a hard edge; more is softer, as the shadow of a light larger than a point.
        float softness = 1.5f;

        // The shadows of the sun of what moves (the dogs, the bodies; the rest is baked): on or off, how far the square
        // area of its shadow map reaches on either side of its middle, which lies in front of the eyes (meters), and the
        // pixels on a side of its map. 2048 over 40 m: a texel of 2 cm.
        bool isSunEnabled = true;
        float sunHalfSize = 20.0f;
        int sunMapSize = 2048;

        // The shadow the weapon in the hands and the hands throw on each other, from the light that lights them most
        // (see Renderer/WeaponShadow.h): on or off.
        bool isWeaponEnabled = true;

        // The beams of the sun in the fog (see Renderer::LevelSunShadow and FogVolume): on (off, the sun lights only the
        // fog under the open sky, evenly, and none in the buildings) and how much more of the sun the fog sends forwards than
        // back (the g of the Henyey-Greenstein function: 0 the same every way, 0.9 almost only towards the sun).
        bool areLightShaftsEnabled = true;
        float forwardScattering = 0.35f;

        // How sharply the beams stand out (0..1): 1 the sun exactly where the shadow map says it shines, which was too
        // bright in the dark hall once the eyes had adapted to it; less blends that with the sun the probes see around, on
        // average (so in the open air, where both see the whole sun, the haze stays as it was).
        float lightShaftStrength = 0.5f;

        bool operator==(const ShadowSettings&) const = default;
    };

    struct RenderSettings;

    // The render scale the game uses, on this video card (see RenderSettings::renderScale): the one the Graphics window
    // changes too.
    [[nodiscard]] float& GetActiveRenderScale(RenderSettings& settings) noexcept;
    [[nodiscard]] float GetActiveRenderScale(const RenderSettings& settings) noexcept;

    // The same for the way the scene is stretched (see RenderSettings::upscaling).
    enum class Upscaling;
    [[nodiscard]] Upscaling& GetActiveUpscaling(RenderSettings& settings) noexcept;
    [[nodiscard]] Upscaling GetActiveUpscaling(const RenderSettings& settings) noexcept;

    // How a scene drawn smaller than the screen (RenderSettings::renderScale) is stretched over it.
    enum class Upscaling
    {
        // Every pixel of the screen a smooth blend of the 4 nearest of the scene: soft, the stairs of the edges larger.
        Bilinear = 0,

        // AMD FidelityFX Super Resolution 1 (FsrUpscale.frag, FsrSharpen.frag): stretched along the edges, so they stay
        // sharp across, then sharpened. Close to the full size at 0.75.
        FSR = 1,

        // Stretched smoothly like Bilinear, then sharpened by the second pass of FSR (FsrSharpen.frag) in the same pass: about
        // as sharp across the edges as FSR at a fraction of its cost (its stretching, 12 reads and the shape of the edges
        // for every pixel of the screen, took 2.2 ms of the 33 of a frame of the Intel laptop, this about 0.9).
        Sharpened = 2,
    };

    // How the stairs of the edges are smoothed (anti-aliasing), after Present.
    enum class AntiAliasing
    {
        // Not at all: every edge a stair of pixels.
        None = 0,

        // FXAA (Fxaa.frag): the finished picture is searched for edges, and the pixels along them are blended across.
        // One cheap pass; a stair thinner than a pixel can still flicker.
        FXAA = 1,

        // Temporal anti-aliasing (see Renderer::TemporalAntiAliasing): the camera jittered by a fraction of a pixel
        // every frame, the frames blended over time, before the bloom; Present sharpens the picture as it reads it (the
        // second pass of FSR, a stop softer), so the pixel textures stay crisp.
        TAA = 2,
    };

    // Camera motion blur (see Renderer::MotionBlur): what the turning and running of the player move across the screen,
    // smeared along its way.
    struct MotionBlurSettings
    {
        // Off by default: many players do not like it in a shooter.
        bool isEnabled = false;

        // How much of the motion of a frame is smeared: the part of the frame a camera's shutter is open (0.5: half).
        float strength = 0.5f;

        // The longest smear, in pixels of the scene: a fast turn smears no further.
        float maxLengthInPixels = 32.0f;

        bool operator==(const MotionBlurSettings&) const = default;
    };

    // The look of a film camera over the finished picture (Present.frag).
    struct FilmSettings
    {
        // The vignette: the picture darkens towards its corners, as through the lens of a camera, which lets less light
        // reach the edges of the film. Strength: how much darker the corners are (0.3: 30%), the middle never.
        bool isVignetteEnabled = true;
        float vignetteStrength = 0.3f;

        // Film grain: a fine noise, new every frame, most in the middle tones and the darks, as the grains of silver of
        // a film. Strength: how far a pixel may move up or down, of the whole range of the screen.
        bool isGrainEnabled = true;
        float grainStrength = 0.04f;

        // Chromatic aberration after a blow (see Gameplay::DamageReaction): red is moved outwards from the middle of the
        // picture and blue inwards, as by a lens that bends the colors differently. Strength: how far apart they are at
        // the corners after the strongest blow, of the size of the screen (0.02: 2%). Test: split as after a blow of this
        // much (0..1) all the time, to see it without being hit.
        bool isChromaticAberrationEnabled = true;
        float chromaticAberrationStrength = 0.02f;
        float chromaticAberrationTest = 0.0f;

        bool operator==(const FilmSettings&) const = default;
    };

    // The color grade of the picture (see Renderer::ColorGrade).
    struct ColorGradeSettings
    {
        // Off: the colors as the tone mapping leaves them.
        bool isEnabled = true;

        // The grade, read from the grade file of the episode when the game starts; the Post effects window changes it live
        // (not saved: the file keeps the grade of the game).
        ColorGrade grade;

        bool operator==(const ColorGradeSettings&) const = default;
    };

    // The glow around bright light (see Renderer::Bloom).
    struct BloomSettings
    {
        // Off: a torch is a bright spot with a hard edge.
        bool isEnabled = true;

        // How much of the blurred picture is mixed into the scene: everything gets a little of it, and only light far
        // brighter than its surroundings (a flame, the sun in a window) has enough to show a glow. More: a dreamy haze.
        float strength = 0.04f;

        bool operator==(const BloomSettings&) const = default;
    };

    // How the exposure follows the brightness of the frame (see Renderer::EyeAdaptation).
    struct EyeAdaptationSettings
    {
        // Off: the exposure is only the stops of the Post effects window, as before.
        bool isEnabled = true;

        // The share of the darkest and of the brightest pixels left out of the average brightness: a torch, a bright
        // window or a black doorway do not decide the exposure of the whole frame.
        float darkestIgnored = 0.1f;
        float brightestIgnored = 0.1f;

        // The average brightness of a frame (stops, before the exposure) that keeps the exposure as it is: the sunny
        // courtyard of the chapel, which the level was lit and its textures picked for. A frame darker than this is made
        // brighter, but only by strength of the difference: 1 would make every room as bright as the courtyard (the dark
        // hall like day), 0 leaves every room as it is. The hall averages 6.5 stops below the courtyard; at 0.8 it gets
        // 5.2 stops brighter: its dark corners show their stones, and it is still darker than outside (picked by eye).
        float referenceStops = -4.5f;
        float strength = 0.8f;

        // The lowest and the highest exposure it may choose, in stops: a black room is not lit up into day.
        float minimumStops = -2.0f;
        float maximumStops = 7.0f;

        // How fast it follows, per second (a speed of 1 covers 63% of the way in a second, 95% in three): into light
        // faster than into darkness, like the eye.
        float speedToLight = 3.0f;
        float speedToDark = 1.0f;

        bool operator==(const EyeAdaptationSettings&) const = default;
    };

    struct RenderSettings
    {
        // Draw only the edges of triangles instead of filled surfaces: shows how surfaces are cut into triangles,
        // and reveals holes, extra triangles or faces turned the wrong way.
        bool isWireframeEnabled = false;

        // Draw the axes of the world at its origin as arrows over everything: X red, Y (up) green, Z blue, 1 meter long.
        // Shows where the origin is and which way the axes point.
        bool areWorldAxesVisible = false;

        // Show every light as debug lines: a star where it is and where its light ends (see AddLightDebugLines).
        bool areLightsVisible = false;

        // The brightness of the scene before tone mapping, in stops like a camera: every +1 doubles it, every -1 halves
        // it, 0 leaves it as it is. A dark crypt will want more, a sunny street less.
        float exposureStops = 0.0f;

        // The brightness the player chose in the options (see UI::GetBrightnessStops), added to exposureStops. Kept in the
        // options of the player, not in the graphics settings of the game (Graphics.settings), so it has no name there.
        float brightnessStops = 0.0f;

        EyeAdaptationSettings eyeAdaptation;

        ShadowSettings shadows;

        AmbientOcclusionSettings ambientOcclusion;

        ReflectionSettings reflections;

        CloudSettings clouds;

        BloomSettings bloom;

        ColorGradeSettings colorGrade;

        FilmSettings film;

        MotionBlurSettings motionBlur;

        ToneMapping toneMapping = ToneMapping::ACES;

        AntiAliasing antiAliasing = AntiAliasing::FXAA;

        ShadingView shadingView = ShadingView::Final;

        // The parts of the Lit shader skipped (bits of LitShaderPart): only the render sweep sets any.
        int skippedLitParts = 0;

        // A preview of the sun of the level (see Renderer::Sun) lighting it directly, times this: without shadows, it lights
        // through roofs as well, so it is off; its real light is baked into the lightmaps. And ambientIntensity of light
        // from everywhere, so a surface no light reaches is not black.
        float sunPreview = 0.0f;
        float ambientIntensity = 0.35f;

        // The fog of the level (see Renderer::Fog), and a factor for its density, to see how thick looks right.
        bool isFogEnabled = true;
        float fogDensityScale = 1.0f;

        // How large the scene is drawn, as a part of the screen along each side (0.5..1), stretched over the screen then
        // (see SceneFramebuffer::Present). Lit.frag costs the same for every pixel, and an integrated video card spends
        // most of a frame on it: 0.75 draws 56% of the pixels. The game interface is drawn at the full size.
        // On a video card built into the processor (see IsIntegratedGPU) integratedRenderScale is used instead: on the
        // Intel UHD of the laptop the game is tried on, 0.75 through FSR gave about 15 ms of a 50 ms frame back, and looked
        // nearly the same. Which one the game uses is isIntegratedGPU, found at the start (not saved).
        float renderScale = 1.0f;
        float integratedRenderScale = 0.75f;
        bool isIntegratedGPU = false;

        // How the smaller scene is stretched over the screen, and how sharp FSR leaves it: stops below the sharpest (0),
        // every stop half as sharp. On a video card built into the processor integratedUpscaling is used instead (like
        // integratedRenderScale): on the Intel laptop FSR took 3.1 ms of a frame, Sharpened 0.8, and looked nearly the same.
        Upscaling upscaling = Upscaling::FSR;
        Upscaling integratedUpscaling = Upscaling::Sharpened;
        float fsrSharpnessStops = 0.2f;

        // Parallax occlusion mapping of the materials that have a height map (see Renderer::Material::height), and a
        // factor for their depth, to see how deep looks right.
        bool isParallaxEnabled = true;
        float parallaxDepthScale = 1.0f;

        // How many steps parallax takes into the relief: more is smoother at a grazing angle and costs more. The height
        // maps of masonry are flat stones with joints between them (see Tools/MaterialMaps), and 4 steps find the joints
        // as well as 16 did, with fewer bumps along their straight edges.
        int parallaxStepCount = 4;

        // Highlights widened where the normal changes fast between pixels, so they do not flicker when the camera moves
        // (see Lit.frag).
        bool isSpecularAntiAliasingEnabled = true;

        // The depth of the opaque world drawn first (see DrawDepthPrepass), so the lit pass lights every pixel once: the
        // faces hidden behind others are never lit. Off in wireframe (its edges are not where the faces are).
        bool isDepthPrepassEnabled = true;

        // FSR 3 in place of the resolve of temporal anti-aliasing and of the stretching of Present (see Renderer::Fsr3), from
        // as little as a third of the screen. Set by the option UPSCALING (see UI::ApplyGraphicsOptions); not saved here.
        bool isFsr3Enabled = false;

        // The square texels of the world, the models and the effects smoothed (see TextureStore::SetSmoothed). Set by the
        // option TEXTURE SMOOTHING; not saved here.
        bool areTexturesSmoothed = false;

        bool operator==(const RenderSettings&) const = default;
    };
}
