#version 460 core

// Lights a surface by its material (see Renderer::Material and Documentation/ARCHITECTURE.md, section 6, materials): the
// physically based model most games use, Cook-Torrance with the GGX distribution of microfacets, metallic-roughness like
// glTF. Everything is in the coordinates of the camera (see Lit.vert) and in linear values; the result goes into the HDR
// framebuffer, and Present fits it onto the screen.
//
// The light: the lights of the level (see Renderer::LightBuffer), the sun of the level and a weak light from everywhere
// (see Renderer::SceneLighting). Every light is added by the same function (LightSurface), so a torch lights a surface in
// the same way as the sun, only weaker with the distance. The faces of the level, once their lightmap is baked, take the
// light of the static lights, the sun and the sky from it instead, with shadows (see uniUsesLightmap); the models and the
// weapon take the sun and the sky from the light probes baked with it (see uniHasProbes). Before that, the sun lights
// only as a preview (see RenderSettings::sunPreview).

layout(location = 0) in vec2 TexCoord;
layout(location = 1) in vec3 ViewPosition;
layout(location = 2) in vec3 ViewNormal;
layout(location = 3) in vec4 ViewTangent;
layout(location = 4) in float WorldHeight;
layout(location = 5) in vec2 LightmapTexCoord;
layout(location = 6) flat in uvec4 Fires;

// The maps of the material. A map the material does not have is a built-in texture of one texel (flat, white, black).
layout(binding = 0) uniform sampler2D uniAlbedoTexture;
layout(binding = 1) uniform sampler2D uniNormalTexture;
layout(binding = 2) uniform sampler2D uniMetalRoughnessTexture;
layout(binding = 3) uniform sampler2D uniEmissiveTexture;
layout(binding = 4) uniform sampler2D uniHeightTexture;

// The baked light of the level (see Renderer/Lightmap.h), read at LightmapTexCoord when uniUsesLightmap is set.
layout(binding = 5) uniform sampler2D uniLightmap;

// The light of the four fires of the face (see Fires) as white fires of intensity 1, a fire in a channel, at the same place
// (see Renderer::GLTexture::CreateFireLightmap): a channel holds sqrt(light / LargestFireLight).
layout(binding = 12) uniform sampler2D uniFireLightmap;

// The light probes of the level (see Renderer::LightProbeVolume), read in the world when uniHasProbes is set: (a, b) of
// red, green and blue, and how much of the sun is seen.
layout(binding = 6) uniform sampler3D uniProbesRed;
layout(binding = 7) uniform sampler3D uniProbesGreen;
layout(binding = 8) uniform sampler3D uniProbesBlue;
layout(binding = 9) uniform sampler3D uniProbesSun;

// The fog volume of the frame (see CalculateFogColor): the light of the fog in front of every pixel.
layout(binding = 11) uniform sampler3D uniFogVolume;

// The factors the maps are multiplied by.
layout(location = 4) uniform vec4 uniBaseColorFactor;
layout(location = 5) uniform float uniRoughnessFactor;
layout(location = 6) uniform float uniMetalnessFactor;
layout(location = 7) uniform vec3 uniEmissiveFactor;

// The light: the direction towards the sun (length 1), its light, the light from everywhere.
layout(location = 8) uniform vec3 uniSunDirection;
layout(location = 9) uniform vec3 uniSunColor;
layout(location = 10) uniform vec3 uniAmbientColor;

// What to show: the value of Renderer::ShadingView.
layout(location = 11) uniform int uniShadingView;

// How deep the relief of parallax occlusion mapping goes, in texture coordinates; 0 for a flat surface (see FollowRelief).
layout(location = 12) uniform float uniParallaxDepth;
// How strongly the normal map tilts the surface (see Renderer::Material::normalScale).
layout(location = 71) uniform float uniNormalScale;
// How much of the highlight the surface has (see Renderer::Material::specularFactor).
layout(location = 72) uniform float uniSpecularFactor;

// Whether highlights are widened where the normal changes fast (see WidenRoughness), and how many steps parallax takes.
layout(location = 13) uniform bool uniIsSpecularAntiAliasingEnabled;
layout(location = 14) uniform int uniParallaxStepCount;

// The lights of the level, in the coordinates of the camera, as Renderer::ShaderLight packs them: a vec3 is aligned like
// a vec4 in a storage buffer, so every vec4 carries one more number in its w.
struct Light
{
    vec4 positionAndRange;        // xyz where it is, w where its light ends (meters)
    vec4 colorAndType;            // rgb color times intensity (the light at 1 m), w 0 point or 1 spot
    vec4 directionAndOuterCosine; // xyz where a spot shines, w the cosine of its outer cone angle
    vec4 innerCosine;             // x the cosine of its inner cone angle, y 1 if its shadows are in the shadow map
};

// The shadow map of the light marked in the light buffer (see Renderer::ShadowMap): read as a sampler2DShadow, it compares
// the depth it is given with the depth stored and answers 1 lit, 0 in shadow, blended over the 4 nearest texels. The
// matrix takes a point from the coordinates of the camera into its texture (xy 0..1 across it, z the depth to compare),
// and the reads of the soft edge are spread this many texels apart.
layout(binding = 13) uniform sampler2DShadow uniShadowMap;
layout(location = 36) uniform mat4 uniViewToShadow;
layout(location = 37) uniform float uniShadowSoftness;

// The shadow map of the sun, which holds only the models that move (the dogs, the bodies; see
// Renderer::ShadowCasters::MovingModels), over a square area in front of the eyes; whether there is one this frame, and the
// matrix from the coordinates of the camera into its texture (an orthographic projection: no division by w is needed).
layout(binding = 14) uniform sampler2DShadow uniSunShadowMap;
layout(location = 38) uniform bool uniHasSunShadow;
layout(location = 39) uniform mat4 uniViewToSunShadow;

// The shadow of the sun of the whole level (see Renderer::LevelSunShadow): the depth of everything opaque that never
// moves, the color the stained glass lets through and the depth of the glass; whether it is drawn, and the matrix from
// the coordinates of the camera into it. For the sun on the models (see CalculateLevelSun).
layout(binding = 15) uniform sampler2DShadow uniLevelSunDepth;
layout(binding = 16) uniform sampler2D uniLevelGlassColor;
layout(binding = 17) uniform sampler2DShadow uniLevelGlassDepth;
layout(location = 73) uniform bool uniHasLevelSunShadow;
layout(location = 74) uniform mat4 uniViewToLevelSun;

// How much brighter the light of the probes is: 1 for the world, more for the weapon in the hands (see
// Renderer::SceneLighting::ambientScale).
layout(location = 75) uniform float uniAmbientScale;
// How many mipmap levels finer the maps are read: 0, or below 0 with FSR 3 (see Renderer::SceneLighting::mipBias).
layout(location = 79) uniform float uniMipBias;

// The ambient occlusion of the frame (see Renderer::AmbientOcclusion): r how open the pixel is, g its depth in front of the
// eyes (meters); whether there is one (not for the weapon in the hands, which is not in it) and how deep it darkens (the
// power of the openness, see Renderer::AmbientOcclusionSettings::strength).
layout(binding = 18) uniform sampler2D uniAmbientOcclusion;

// The shadow the weapon in the hands throws on the hands and itself (see Renderer/WeaponShadow.h and
// CalculateWeaponShadow): its own map, which light it is the shadow of (-1 the sun, else the place of the lamp in the
// light buffer; -2 for everything but the weapon) and the matrix from the coordinates of the camera into the map (-1..1).
layout(binding = 19) uniform sampler2DShadow uniWeaponShadowMap;
layout(location = 60) uniform int uniWeaponShadowLight;
layout(location = 61) uniform mat4 uniViewToWeaponShadow;
const int WeaponShadowFromSun = -1;
layout(location = 40) uniform bool uniHasAmbientOcclusion;
layout(location = 41) uniform float uniAmbientOcclusionStrength;

// Defined OPAQUE (the variant "Shaders/Lit#OPAQUE", which the render system draws a surface without cut-outs with, see
// GLTexture::HasCutOuts) the shader never discards a pixel, so the GPU may test the depth before it runs the shader, and
// the pixels hidden behind a surface drawn before are never lit at all. A shader that may discard must run first, as the
// GPU cannot know before whether the pixel is written: every surface behind another was lit for nothing. Asked for
// explicitly, as the driver would not always do it on its own.
#ifdef OPAQUE
layout(early_fragment_tests) in;
#endif

// Defined LIGHTMAPPED too ("Shaders/Lit#OPAQUE#LIGHTMAPPED", which the render system draws a face of the level with, see
// SystemShaders::litLevel) the shader leaves out what such a face never needs: the light probes and the plain sun of a
// model, the list of lamps of a model, the shadow of the weapon, the views of the data. Not to save their work (a face
// skips it anyway), but their size: an Intel video card runs a big shader for 8 pixels at once instead of 16, and every
// pixel of the shader costs about twice as much. Measured on the route: 31.1 FPS -> 32.3 with the faces of the level in
// the smaller shader. The views of the data draw the level with the full shader.

// Parts of this shader skipped, to measure what each costs (the render sweep, see Renderer::LitShaderPart); 0 in the game.
layout(location = 42) uniform int uniSkippedParts;
const int SkipLamps = 1;
const int SkipFireFlicker = 2;
const int SkipSunShadow = 4;
const int SkipAmbientOcclusion = 8;
const int SkipFog = 16;
const int SkipLightmap = 32;
const int SkipSurfaceMaps = 64;
bool IsSkipped(int part) { return (uniSkippedParts & part) != 0; }

// The lights that are not static come first in the buffer: uniDynamicLightCount of the uniLightCount (see
// Renderer::LightBuffer).
// The lights of a model: only those that reach it (see Renderer::GatherLampsReaching), uniLampListCount of the places in
// uniLampList; -1 for a draw without such a list (the faces of the level go through the dynamic lights, see below).
layout(location = 43) uniform int uniLampListCount;
layout(location = 44) uniform int uniLampList[16];

layout(std430, binding = 1) readonly buffer Lights
{
    Light uniLights[];
};
layout(location = 15) uniform int uniLightCount;
layout(location = 31) uniform int uniDynamicLightCount;

// How the light of every fire of the level differs this frame from the steady light it was baked at: rgb its color times
// (intensity now - steady intensity), see Renderer::FireBuffer. uniFireCount of them; 0 on a mesh without the light of
// the fires.
layout(std430, binding = 2) readonly buffer FireFlickers
{
    vec4 uniFireFlickers[];
};
layout(location = 32) uniform int uniFireCount;

// The fog (see Renderer::Fog): its color, its density at its base height, how fast it thins out upwards, and the height
// of the eyes in the world. Density 0: no fog.
layout(location = 16) uniform vec3 uniFogColor;
layout(location = 17) uniform float uniFogDensity;
layout(location = 18) uniform float uniFogHeightFalloff;
layout(location = 19) uniform float uniFogBaseHeight;
layout(location = 20) uniform float uniCameraHeight;

// The size of the lightmap in luxels, for the debug view of its grid.
layout(location = 21) uniform vec2 uniLightmapSize;

// Whether this mesh is lit by the lightmap: the faces of the level once it is baked. The lightmap holds the light of the
// static lights and the sun on them, shadows included, so those are not added again.
layout(location = 22) uniform bool uniUsesLightmap;

// Whether the level has light probes (once it is baked). A mesh without a lightmap (the models, the weapon) then takes
// the light of the sky and of the faces around from them, and the sun as much as they see it, instead of the sun
// preview and the ambient light. The probes are found in the world: uniViewToWorld takes the coordinates of the camera
// back into the world, and FindProbes finds a point of the world in the textures of the probes.
layout(location = 23) uniform bool uniHasProbes;
layout(location = 24) uniform mat4 uniViewToWorld;
layout(location = 25) uniform vec3 uniProbeCorner;
layout(location = 26) uniform vec3 uniProbeScale;
layout(location = 27) uniform vec3 uniProbeSunColor;

// The two grids of probes (see Renderer::LightProbeVolume): the fine one over the area of the fights, the coarse one over
// the whole level, stacked one after the other along z in the same textures. uniProbeCorner and uniProbeScale find a
// point in the fine one (in texels: (point - corner) * scale), these in the coarse one; the sizes of both in texels (the
// coarse one 0 when there is none).
layout(location = 62) uniform vec3 uniProbeCoarseCorner;
layout(location = 63) uniform vec3 uniProbeCoarseScale;
layout(location = 64) uniform vec3 uniProbeFineSize;
layout(location = 65) uniform vec3 uniProbeCoarseSize;

// Where a point of the world is in the textures of the probes (0..1 on every axis): in the fine grid where it covers the
// point, else in the coarse one. Inside a grid the point is kept between the centers of its edge texels, so the
// filtering of the texture never mixes the two grids (beyond its edge a grid repeats its edge probes, as before).
vec3 FindProbes(vec3 worldPosition)
{
    vec3 atlasSize = vec3(textureSize(uniProbesSun, 0));
    vec3 fine = (worldPosition - uniProbeCorner) * uniProbeScale;
    bool isInFine = all(greaterThanEqual(fine, vec3(0.0))) && all(lessThanEqual(fine, uniProbeFineSize));
    if (isInFine || uniProbeCoarseSize.x == 0.0)
        return clamp(fine, vec3(0.5), uniProbeFineSize - 0.5) / atlasSize;
    vec3 coarse = clamp((worldPosition - uniProbeCoarseCorner) * uniProbeCoarseScale, vec3(0.5), uniProbeCoarseSize - 0.5);
    return (coarse + vec3(0.0, 0.0, uniProbeFineSize.z)) / atlasSize;
}

// Whether there is a fog volume this frame (the level has probes), the depths where its first and last slices end, and
// 1 / the size of the scene in pixels (see CalculateFogColor).
layout(location = 28) uniform vec2 uniFogVolumeDepths;
layout(location = 29) uniform vec2 uniInverseScreenSize;
layout(location = 30) uniform bool uniHasFogVolume;

// Stained glass (see Renderer::Material::transmission): how much of the light behind the surface comes through it, in the
// color of its texture; 0 for everything opaque.
layout(location = 35) uniform float uniTransmission;

// How far behind a pane of glass its light from behind is measured (meters): past the pane (4 map units, 0.125 m) into
// the air on the other side, but less than the distance between two probes, so the probes there say what is outside.
const float GlassBackDistance = 0.4;

layout(location = 0) out vec4 FragColor;

const float Pi = 3.14159265;

// Texels less opaque than this are cut out (see main).
const float AlphaCutoff = 0.5;

// How much light a surface that is not a metal reflects when looked at straight on: about 4% for stone, wood, plastic,
// skin (F0, the reflectance at 0 degrees). A metal reflects its own color instead.
const vec3 DielectricReflectance = vec3(0.04);

// A roughness of exactly 0 gives an infinitely small, infinitely bright highlight (a division by almost 0 below).
const float MinimumRoughness = 0.045;

const int ShadingViewFinal = 0;
const int ShadingViewBaseColor = 1;
const int ShadingViewNormals = 2;
const int ShadingViewRoughness = 3;
const int ShadingViewMetalness = 4;
const int ShadingViewHeight = 5;
const int ShadingViewLightmapLuxels = 6;
const int ShadingViewFireLayers = 7;
const int ShadingViewLightOnly = 8;
const int ShadingViewAmbientOcclusion = 9;
const int ShadingViewNotANumber = 10;

// The brightest light the lightmap of the fires holds (see Baking::LargestFireLight).
const float LargestFireLight = 16.0;

const float LightTypeSpot = 1.0;

// The light of a lamp grows as 1 / distance^2 towards it, without bound; closer than 10 cm it is not allowed to grow
// any more, so a surface touching the lamp does not turn infinitely bright.
const float MinimumLightDistanceSquared = 0.01;

// The most steps parallax occlusion mapping may take, whatever the Renderer window asks (a loop must have a bound).
const int MaximumParallaxSteps = 64;

// Parallax fades out between these numbers of texels of the height map a pixel covers (see CalculateParallaxFade).
const float ParallaxFadeStart = 1.0;
const float ParallaxFadeEnd = 2.0;

// And between these distances from the eye, in meters. Our textures are small (64 x 64), so a texel covers a pixel until
// far away, and the fade by texels alone left parallax on every wall in sight (its steps were the most expensive part of
// a frame on the steps of the chapel, before the opaque surfaces tested the depth first). Over 15 m, so the end of the
// relief is not seen as a line on the floor; beyond 30 m the relief of a joint is a few pixels and is not missed.
const float ParallaxFadeStartDistance = 15.0;
const float ParallaxFadeEndDistance = 30.0;

// Specular anti-aliasing (see WidenRoughness): how strongly the change of the normal widens the highlight, and the most
// it may add, the numbers of Filament (the renderer of Google).
const float SpecularAntiAliasingVariance = 0.25;
const float SpecularAntiAliasingLimit = 0.18;

// The change of the texture coordinates from one pixel of the screen to the next, in x and in y. Every map is read with
// them (textureGrad), not with the derivatives of the coordinates after parallax, which jump at the edges of the relief
// and would pick a far too small mipmap level there.
vec2 TexCoordStepX;
vec2 TexCoordStepY;

// The mipmap level is the log2 of the texels a step covers: steps shorter by 2^bias read bias levels finer (textureGrad
// takes no bias of its own). Only for reading the maps: the parallax fades by the steps as they are.
vec4 Sample(sampler2D map, vec2 texCoord)
{
    float scale = exp2(uniMipBias);
    return textureGrad(map, texCoord, TexCoordStepX * scale, TexCoordStepY * scale);
}

// The axes of the texture on the surface at this pixel, in the coordinates of the camera: the columns are the tangent
// (where U grows), the bitangent (where V grows) and the normal (out of the surface).
mat3 CalculateTextureAxes()
{
    vec3 normal = normalize(ViewNormal);

    // Interpolated between the vertices, the tangent may lean out of the surface a little: the part along the normal
    // is removed (Gram-Schmidt), so the three axes stay at right angles.
    // A mesh without tangents (or one along the normal) leaves nothing: any direction across the normal will do then,
    // instead of the NaN of normalize(0).
    vec3 tangent = ViewTangent.xyz - normal * dot(ViewTangent.xyz, normal);
    if (dot(tangent, tangent) < 1e-12)
        tangent = cross(normal, abs(normal.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0));
    tangent = normalize(tangent);
    vec3 bitangent = cross(normal, tangent) * ViewTangent.w;

    return mat3(tangent, bitangent, normal);
}

// How much of the depth of parallax is left at this pixel: 1 while a texel of the height map covers at least a pixel
// of the screen, fading to 0 by the time a pixel covers two texels. Farther away the relief is too fine to be seen, and
// the steps into it are saved. The steps of the texture coordinates from pixel to pixel, times the size of the map,
// are the texels a pixel covers along x and along y of the screen; their geometric mean is the texels along a side of
// a square of the same area (at a grazing angle one of them is long, the other short).
float CalculateParallaxFade()
{
    vec2 size = vec2(textureSize(uniHeightTexture, 0));
    float texelsPerPixel = sqrt(length(TexCoordStepX * size) * length(TexCoordStepY * size));
    float byTexels = 1.0 - smoothstep(ParallaxFadeStart, ParallaxFadeEnd, texelsPerPixel);
    float byDistance = 1.0 - smoothstep(ParallaxFadeStartDistance, ParallaxFadeEndDistance, length(ViewPosition));
    return byTexels * byDistance;
}

// Parallax occlusion mapping: where the eye really meets the relief. The surface is drawn flat, but its height map says
// it has bumps; seen from the side, a stone in front hides the joint behind it. Starting at the flat surface (depth 0,
// the white of the height map), the ray of the eye goes into the relief in equal steps of depth, moving across the
// texture as it goes (the steeper the angle, the farther), until it is below the relief: there it has hit it. The
// texture coordinates of that point are returned, and every map is read there. viewInTexture is the direction towards
// the eye in the axes of the texture (z out of the surface, above 0).
vec2 FollowRelief(vec2 texCoord, vec3 viewInTexture, float depth)
{
    // The same number of steps at every angle: a number that changed with the angle would move the edges of the stones
    // from step to step while the camera turns, and they would ripple.
    int stepCount = clamp(uniParallaxStepCount, 1, MaximumParallaxSteps);
    float stepDepth = 1.0 / float(stepCount);

    // Across the whole depth the eye moves this far over the texture: x and y over z (similar triangles), times the depth
    // of the relief. Away from the eye, so it is subtracted. z is kept above 0.05: at a grazing angle the shift grows
    // without bound.
    vec2 shiftPerStep = viewInTexture.xy / max(viewInTexture.z, 0.05) * depth / float(stepCount);

    vec2 current = texCoord;
    float rayDepth = 0.0;
    float reliefDepth = 1.0 - Sample(uniHeightTexture, current).r;
    for (int stepIndex = 0; stepIndex < stepCount && rayDepth < reliefDepth; ++stepIndex)
    {
        current -= shiftPerStep;
        rayDepth += stepDepth;
        reliefDepth = 1.0 - Sample(uniHeightTexture, current).r;
    }

    // The ray crossed the relief between the last two steps: how far below it is now and how far above it was a step
    // ago give the point of the crossing between them (the two lines meet where their differences cancel).
    vec2 previous = current + shiftPerStep;
    float belowNow = reliefDepth - rayDepth;
    float aboveBefore = (1.0 - Sample(uniHeightTexture, previous).r) - (rayDepth - stepDepth);
    float weight = belowNow / (belowNow - aboveBefore);
    return mix(current, previous, clamp(weight, 0.0, 1.0));
}

// The direction the surface faces at this pixel: the normal of the vertices, bent by the normal map. The normal map
// stores a direction in the axes of the texture (x along U, y along V, z out of the surface), each from -1..1 as 0..1;
// the axes turn it into the coordinates of the camera.
vec3 CalculateSurfaceNormal(mat3 textureAxes, vec2 texCoord)
{
    vec3 mapped = Sample(uniNormalTexture, texCoord).xyz * 2.0 - 1.0;
    mapped.xy *= uniNormalScale;
    return normalize(textureAxes * mapped);
}

// Specular anti-aliasing ("geometric", Kaplanyan and Hoffman 2016, as in Filament): a highlight smaller than a pixel
// flickers when the camera moves, because each pixel samples one point of it, now on it, now off it. Where the normal
// changes a lot from one pixel to the next (bumps of a normal map seen from afar, edges of the relief), the pixel
// covers many directions at once; adding that spread to the roughness widens the highlight to what the pixel really
// sees. The squares of the changes of the normal along x and y estimate the spread; it is added to roughness^2 (alpha,
// what the highlight uses) and limited, so a smooth wet floor does not turn matte far away.
float WidenRoughness(float roughness, vec3 normal)
{
    vec3 changeX = dFdx(normal);
    vec3 changeY = dFdy(normal);
    float variance = SpecularAntiAliasingVariance * (dot(changeX, changeX) + dot(changeY, changeY));
    float widening = min(2.0 * variance, SpecularAntiAliasingLimit);
    return sqrt(clamp(roughness * roughness + widening, 0.0, 1.0));
}

// GGX ("Trowbridge-Reitz"): how many of the microfacets face exactly halfway between the light and the eye, the ones
// that reflect the light into the eye. alpha = roughness^2 (squared, so the slider feels even). Smooth: almost all
// microfacets face the same way, a small bright highlight; rough: spread, a wide dim one.
float DistributeMicrofacets(float normalDotHalf, float alpha)
{
    float alpha2 = alpha * alpha;
    float denominator = normalDotHalf * normalDotHalf * (alpha2 - 1.0) + 1.0;
    return alpha2 / (Pi * denominator * denominator);
}

// Smith with Schlick's approximation: how many microfacets are neither in the shadow of others (towards the light) nor
// hidden behind others (towards the eye). k as in the lighting of Unreal Engine 4: (roughness + 1)^2 / 8.
float ShadowMicrofacets(float normalDotView, float normalDotLight, float roughness)
{
    float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    float towardsView = normalDotView / (normalDotView * (1.0 - k) + k);
    float towardsLight = normalDotLight / (normalDotLight * (1.0 - k) + k);
    return towardsView * towardsLight;
}

// Fresnel with Schlick's approximation: any surface reflects more at a grazing angle (a wet floor far ahead is a mirror,
// under the feet it is not). reflectance is F0, the reflection straight on.
vec3 Reflect(float viewDotHalf, vec3 reflectance)
{
    // pow of a negative number is NaN: a cosine a hair above 1 (rounding) would make 1 - it negative.
    return reflectance + (1.0 - reflectance) * pow(max(1.0 - viewDotHalf, 0.0), 5.0);
}

// The reflection probes of the level (see Renderer::ReflectionProbes): the world seen from a few points into cube maps,
// each in ReflectionLevelCount levels, sharp (a mirror) to blurred (a rough surface). A probe: where it stands and the
// layer of its cube map (w), and the corners of its box (w of boxMinimum: 1 with a box, 0 without one: the open air).
// The smallest boxes come first, the probes without a box last (see Renderer::SortReflectionProbes).
struct ReflectionProbe
{
    vec4 positionAndLayer;
    vec4 boxMinimum;
    vec4 boxMaximum;
};
layout(std430, binding = 5) readonly buffer ReflectionProbes
{
    ReflectionProbe uniReflectionProbes[];
};
layout(binding = 20) uniform samplerCubeArray uniReflections;
layout(location = 66) uniform int uniReflectionProbeCount;
const float ReflectionLevelCount = 6.0;

// Meters: how far outside its box a point still takes the probe of the box (see ReadReflection).
const float ProbeBoxMargin = 0.1;

// The screen-space reflections (see Renderer::ScreenReflections): whether they are on for this pass, the depth of the
// frame at half its size (0..1, as uniProjection gives it), the last frame's picture at half its size, and the matrix
// from the coordinates of the camera into the clip space of the last frame. uniProjection is the one of Lit.vert.
layout(location = 2) uniform mat4 uniProjection;
layout(location = 68) uniform bool uniHasScreenReflections;
layout(binding = 21) uniform sampler2D uniScreenDepth;
layout(binding = 22) uniform sampler2D uniHistory;
layout(location = 69) uniform mat4 uniViewToHistory;

// The creatures mirrored in the puddles (see Renderer::PuddleMirror): their picture, the colors multiplied by the alpha
// (1 where a creature is), how many there are, and a sphere around each (in the coordinates of the camera, the radius in w).
layout(binding = 23) uniform sampler2D uniCreatureReflection;
layout(location = 80) uniform int uniMirroredCreatureCount;
layout(location = 81) uniform vec4 uniMirroredCreatures[16];

// Only the smoothest surfaces look for their reflection on the screen (a puddle, blood): all of it up to ScreenRoughStart,
// none from ScreenRoughEnd (a rough reflection is a blur of the whole room, which the probes give as well).
const float ScreenRoughStart = 0.1;
const float ScreenRoughEnd = 0.25;
// How far a ray goes (meters), how many steps it makes at most, and how many texels of the depth a step is long at least.
// The steps are even on the screen, not in the world: every one looks at another texel, so nothing thin is stepped over,
// and a reflection in a puddle, which crosses a hundred texels or so, is followed texel by texel.
const float ScreenRayLength = 20.0;
const int ScreenRayStepCount = 64;
const float ScreenRayStride = 2.0;
// How thick (meters) whatever is seen on the screen is taken to be: a ray farther behind it than this passed behind it (under
// a fence, behind a dog), and goes on. About a dog from its chest to its back.
const float ScreenRayThickness = 0.5;

// How far from the eyes (meters along -z, the coordinates of the camera are negative in front) the surface at a place
// of the screen is. The depth is 0..1; the normalized device depth -1..1 is (P22 z + P32) / -z, solved for z.
float ReadScreenViewZ(vec2 screen)
{
    float depth = textureLod(uniScreenDepth, screen, 0.0).r * 2.0 - 1.0;
    return -uniProjection[3][2] / (depth + uniProjection[2][2]);
}

// Where a point of the camera's coordinates is on the screen, 0..1 each way.
vec2 ProjectToScreen(vec3 point)
{
    vec4 clip = uniProjection * vec4(point, 1.0);
    return clip.xy / clip.w * 0.5 + 0.5;
}

// How much brighter than in a real puddle the creatures are mirrored: water reflects a twentieth of the light or so, and a dark
// dog in it was a black shape without a face.
const float CreatureReflectionGain = 3.5;

// Whether a point (the coordinates of the camera) belongs to a creature that has its own reflection: what the screen shows of
// it is its side towards the eyes, not the one the puddle sees, and gave a reflection drawn out into streaks.
bool IsOnMirroredCreature(vec3 point)
{
    for (int index = 0; index < uniMirroredCreatureCount; ++index)
    {
        vec4 creature = uniMirroredCreatures[index];
        vec3 away = point - creature.xyz;
        if (dot(away, away) < creature.w * creature.w)
            return true;
    }
    return false;
}

// The reflection found on the screen for the ray from origin along direction (the coordinates of the camera, length 1):
// the color of the last frame where the ray first goes behind a surface, and how far it can be trusted (0..1: less near
// the edges of the screen, where a step more would have left it, and at the end of the ray). Nothing (0) if it leaves the
// screen, comes back past the eyes or finds nothing.
//
// A straight line in the world is a straight line on the screen, so the ray is walked there, from the place of its start to
// that of its end (McGuire and Mara 2014). The distance does not grow evenly along it, but 1 / distance does: a point at
// the part s of the line has 1 / z = mix(1 / start z, 1 / end z, s).
vec4 TraceScreenReflection(vec3 origin, vec3 direction)
{
    // The end of the ray, or where it would come back past the eyes.
    const float NearestZ = -0.05;
    float reach = ScreenRayLength;
    if (origin.z + direction.z * reach > NearestZ)
        reach = (NearestZ - origin.z) / direction.z;
    if (reach <= 0.0)
        return vec4(0.0);
    vec3 end = origin + direction * reach;

    vec2 startScreen = ProjectToScreen(origin);
    vec2 across = ProjectToScreen(end) - startScreen;
    float startInverse = 1.0 / origin.z;
    float endInverse = 1.0 / end.z;

    // Only the part of the line on the screen: the nearest of the two edges it runs towards. Never a division by 0.
    vec2 safeAcross = across + mix(vec2(-1e-6), vec2(1e-6), step(0.0, across));
    vec2 toEdges = (step(0.0, safeAcross) - startScreen) / safeAcross;
    float last = clamp(min(toEdges.x, toEdges.y), 0.0, 1.0);

    float texels = length(across * last * vec2(textureSize(uniScreenDepth, 0)));
    float stepCount = clamp(ceil(texels / ScreenRayStride), 1.0, float(ScreenRayStepCount));
    float stride = last / stepCount;

    // Each pixel starts its steps a different part of a step along (interleaved gradient noise, Jimenez 2014), so the
    // steps of a long ray do not show as bands.
    float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    float previous = 0.0;
    float previousZ = origin.z;
    for (float index = 1.0; index <= stepCount; index += 1.0)
    {
        float along = (index - jitter) * stride;
        float rayZ = 1.0 / mix(startInverse, endInverse, along);

        // How far the ray is behind the surface on the screen there (the z of the camera grows towards the eyes). It may
        // have gone in anywhere since the last step, so as far as it went away from the eyes in it is forgiven.
        float behind = ReadScreenViewZ(startScreen + across * along) - rayZ;
        if (behind > 0.0 && behind < ScreenRayThickness + max(previousZ - rayZ, 0.0))
        {
            // Between the last step and this one: halved 4 times, to a part of a texel or so.
            float near = previous;
            float far = along;
            for (int halving = 0; halving < 4; ++halving)
            {
                float middle = 0.5 * (near + far);
                if (ReadScreenViewZ(startScreen + across * middle) > 1.0 / mix(startInverse, endInverse, middle))
                    far = middle;
                else
                    near = middle;
            }

            // At the edge of a thing in front the depth jumps, and the ray is suddenly far behind it: not a hit, it only
            // passed behind that thing. Without this every reflection was smeared by the length of a step.
            vec2 screen = startScreen + across * far;
            float hitZ = 1.0 / mix(startInverse, endInverse, far);
            vec2 device = screen * 2.0 - 1.0;
            vec3 towardsHit = vec3((device.x + uniProjection[2][0]) / uniProjection[0][0],
                                   (device.y + uniProjection[2][1]) / uniProjection[1][1], -1.0);
            float seenZ = ReadScreenViewZ(screen);
            if (seenZ - hitZ < ScreenRayThickness && !IsOnMirroredCreature(towardsHit * -seenZ))
            {
                // The point hit: the direction from the eyes to that place of the screen, as long as its z says.
                vec3 point = towardsHit * -hitZ;

                // The hit in the last frame's picture: carried there by the last frame's matrix.
                vec4 past = uniViewToHistory * vec4(point, 1.0);
                if (past.w <= 0.0)
                    return vec4(0.0);
                vec2 pastScreen = past.xy / past.w * 0.5 + 0.5;
                vec2 edge = min(min(screen, 1.0 - screen), min(pastScreen, 1.0 - pastScreen));
                float trust = smoothstep(0.0, 0.06, min(edge.x, edge.y)) *
                              (1.0 - smoothstep(0.6, 1.0, distance(point, origin) / ScreenRayLength));
                return vec4(textureLod(uniHistory, clamp(pastScreen, 0.0, 1.0), 0.0).rgb, trust);
            }
        }
        previous = along;
        previousZ = rayZ;
    }
    return vec4(0.0);
}

// The probe that reflects the world at position (in the world): the first one whose box holds it (the boxes are sorted
// smallest first), or one without a box; -1 if none. Found once for a pixel, read twice (see ReadReflection).
int FindReflectionProbe(vec3 position)
{
    for (int index = 0; index < uniReflectionProbeCount; ++index)
    {
        ReflectionProbe probe = uniReflectionProbes[index];
        // The walls and the floor of a room lie on the faces of its box, and the position of their pixels, taken back
        // from the eyes, is off by a little that changes with every step: tested exactly, a pixel of the floor would fall
        // in the box of the room and out of it from frame to frame, its reflection jumping between two probes (the floor
        // and the walls flickered). So a point is in the box up to ProbeBoxMargin outside it.
        bool hasBox = probe.boxMinimum.w > 0.5;
        if (hasBox && (any(lessThan(position, probe.boxMinimum.xyz - ProbeBoxMargin)) ||
                       any(greaterThan(position, probe.boxMaximum.xyz + ProbeBoxMargin))))
            continue;
        return index;
    }
    return -1;
}

// What the world reflects into direction at position (both in the world) on a surface of roughness, seen by the probe
// probeIndex (see FindReflectionProbe).
// Box projection: the probe saw its room from its own place, not from the surface. So the ray of the reflection is
// followed from the surface to where it leaves the box (the nearest of the three walls it runs towards), and that point
// is looked up from the probe: the reflection of a wall then lies where the wall really is.
vec3 ReadReflection(int probeIndex, vec3 position, vec3 direction, float roughness)
{
    ReflectionProbe probe = uniReflectionProbes[probeIndex];
    bool hasBox = probe.boxMinimum.w > 0.5;
    vec3 lookup = direction;
    if (hasBox)
    {
        // The wall the ray runs towards on each axis, and how far along the ray it is (never a division by 0).
        vec3 farWalls = mix(probe.boxMinimum.xyz, probe.boxMaximum.xyz, step(0.0, direction));
        vec3 safeDirection = direction + mix(vec3(-1e-5), vec3(1e-5), step(0.0, direction));
        vec3 distances = (farWalls - position) / safeDirection;
        float distance = min(min(distances.x, distances.y), distances.z);
        lookup = position + direction * distance - probe.positionAndLayer.xyz;
    }
    float level = roughness * (ReflectionLevelCount - 1.0);
    return textureLod(uniReflections, vec4(lookup, probe.positionAndLayer.w), level).rgb;
}

// Roughness where a surface that is not a metal starts to reflect the world less, and where it reflects none of it.
const float RoughStart = 0.2;
const float RoughEnd = 0.3;

// The reflection of a probe made as bright as the light at the surface. The probe saw the world from its own place:
// a probe in the middle of the nave sees the open doors and the bright sky behind them, a pillar in a dim corner does
// not, and a gun in the hands should not shine with the sky in a dark hall. So the reflection is scaled by the light
// arriving at the surface (light: the lightmap or the light probes) over the light the probe received from the same side
// (probeLight), by their brightness; never more than twice brighter (a probe sees the lamps only as the walls they lit,
// not their flames). The usual way to fit one probe to many places (normalized reflections, Call of Duty).
vec3 MatchReflectionToLight(vec3 reflection, vec3 light, vec3 probeLight)
{
    const vec3 Weights = vec3(0.2126, 0.7152, 0.0722);
    float ratio = dot(light, Weights) / max(dot(probeLight, Weights), 1e-4);
    return reflection * min(ratio, 2.0);
}

// How much of the light from one direction a surface reflects, on average over the facets of its roughness, seen at
// viewDotNormal (the cosine between the eye and the surface): reflectance straight on, more at a grazing angle (Fresnel),
// and less the rougher it is there, as the facets shade each other. An exact answer is a table (the split-sum of Karis,
// Unreal Engine 4); this is the curve fitted to it that Call of Duty: Black Ops II used on mobile, close enough.
vec3 ApproximateReflectionShare(vec3 reflectance, float roughness, float viewDotNormal)
{
    const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
    const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
    vec4 r = roughness * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * viewDotNormal)) * r.x + r.y;
    vec2 scaleAndBias = vec2(-1.04, 1.04) * a004 + r.zw;
    return reflectance * scaleAndBias.x + scaleAndBias.y;
}

// What a surface is, for the lights (see LightSurface): where it faces, where the eye is, its color and how it reflects.
struct Surface
{
    vec3 normal;
    vec3 towardsView;
    vec3 baseColor;
    vec3 reflectance; // F0, the reflection straight on
    float roughness;
    float metalness;
};

// The light one light sends from the surface into the eye: towardsLight is the direction to the light (length 1),
// light what arrives at the surface (its color and strength there).
vec3 LightSurface(Surface surface, vec3 towardsLight, vec3 light)
{
    // The halfway vector lies between the directions to the eye and to the light. When the light is exactly behind the
    // surface as seen from the eye (the flash of a shot in front of the barrel, looked at along the barrel) the two
    // directions cancel out: normalize of a zero vector is NaN on NVIDIA and AMD (0 on Intel), and one NaN pixel spread
    // by the bloom into a flickering rectangle. A zero halfway stays zero here and lights nothing.
    vec3 halfway = surface.towardsView + towardsLight;
    halfway *= inversesqrt(max(dot(halfway, halfway), 1e-12));

    float normalDotLight = max(dot(surface.normal, towardsLight), 0.0);
    float normalDotView = max(dot(surface.normal, surface.towardsView), 1e-4);
    float normalDotHalf = max(dot(surface.normal, halfway), 0.0);
    float viewDotHalf = clamp(dot(surface.towardsView, halfway), 0.0, 1.0);

    vec3 fresnel = Reflect(viewDotHalf, surface.reflectance) * uniSpecularFactor;

    // The highlight: the light reflected by the microfacets towards the eye (Cook-Torrance).
    float alpha = surface.roughness * surface.roughness;
    vec3 specular = DistributeMicrofacets(normalDotHalf, alpha) *
                    ShadowMicrofacets(normalDotView, normalDotLight, surface.roughness) * fresnel /
                    (4.0 * normalDotView * max(normalDotLight, 1e-4));

    // The scattered light: what is not reflected goes into the surface and comes out evenly in all directions, colored by
    // it (Lambert: its color / pi). A metal has none.
    vec3 diffuse = (1.0 - fresnel) * (1.0 - surface.metalness) * surface.baseColor / Pi;

    // The light lights the surface as much as the surface faces it (normalDotLight).
    return (diffuse + specular) * light * normalDotLight;
}

// The light of a lamp of the level at the surface at position: weaker with the square of the distance (the same light
// spread over a sphere that grows with it), faded out smoothly towards its range, and for a spot also towards the edge
// of its cone. Returns the direction to the lamp in towardsLight.
vec3 ReachLight(Light lamp, vec3 position, out vec3 towardsLight)
{
    vec3 toLamp = lamp.positionAndRange.xyz - position;
    float distanceSquared = dot(toLamp, toLamp);
    towardsLight = toLamp * inversesqrt(max(distanceSquared, 1e-8));

    // A real light never quite ends; this window (as in Unreal Engine 4) brings it to 0 at the range, hardly changing it
    // nearer: (1 - (d / range)^4)^2. Squared distances keep it free of square roots.
    float range = lamp.positionAndRange.w;
    float ratioSquared = distanceSquared / (range * range);
    float window = clamp(1.0 - ratioSquared * ratioSquared, 0.0, 1.0);
    float falloff = window * window / max(distanceSquared, MinimumLightDistanceSquared);

    // A spot: full inside the inner cone, nothing outside the outer one, smooth between. The cosine of the angle between
    // the axis of the spot and the direction from the spot to the surface is their dot product.
    if (lamp.colorAndType.w == LightTypeSpot)
    {
        float cosine = dot(lamp.directionAndOuterCosine.xyz, -towardsLight);
        falloff *= smoothstep(lamp.directionAndOuterCosine.w, lamp.innerCosine.x, cosine);
    }

    return lamp.colorAndType.rgb * falloff;
}

// The reads of the soft edge of a shadow: 12 points spread over a disc of radius 1 (a Poisson disc: none too close to
// another, so few reads cover it evenly), the same for every pixel, so the edge is calm, without the grain of points turned
// at random.
const vec2 ShadowDisc[12] = vec2[](
    vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696, 0.457), vec2(-0.203, 0.621),
    vec2(0.962, -0.195), vec2(0.473, -0.480), vec2(0.519, 0.767), vec2(0.185, -0.893),
    vec2(0.507, 0.064), vec2(0.896, 0.412), vec2(-0.322, -0.933), vec2(-0.792, -0.598));

// How much of the light of the shadowed lamp reaches the surface at position (coordinates of the camera) with the normal
// faceNormal (of the face, not of the normal map), towards the lamp along towardsLight, distanceToLamp meters from it: 1 lit,
// 0 in shadow, between on the soft edge.
float CalculateShadow(vec3 position, vec3 faceNormal, vec3 towardsLight, float distanceToLamp)
{
    // Normal offset: the point is moved a little off its surface before it is looked up, more the farther it is from the
    // lamp (a texel of the map covers more of the world there) and the more the surface turns away from it. The depth of
    // the map is the depth of the texel's middle; without the offset a lit surface would be half behind its own depth
    // and shade itself in stripes ("shadow acne"). With the slope offset of the shadow pass this keeps it clean.
    float grazing = 1.0 - clamp(dot(faceNormal, towardsLight), 0.0, 1.0);
    vec3 offsetPosition = position + faceNormal * (0.01 + 0.02 * grazing) * min(distanceToLamp + 1.0, 10.0);

    // Into the map: the matrix includes the perspective of the lamp, so x, y and z are divided by w.
    vec4 inMap = uniViewToShadow * vec4(offsetPosition, 1.0);
    vec3 coordinates = inMap.xyz / inMap.w;
    if (inMap.w <= 0.0 || coordinates.z >= 1.0)
        return 1.0;

    // PCF (percentage-closer filtering): the average of several compared reads around the point, so the edge of the
    // shadow fades over a few texels instead of a staircase of texels. Each read is already a blend of 4 (see above).
    // Most of the cone is all lit or all in shadow: four reads at the rim of the soft edge first, and if they agree, so
    // does the rest (a shadow or a gap of light narrower than the rim would be missed; at a few texels it is not seen).
    // Only the pixels at the edge of a shadow read all 13.
    float radius = max(uniShadowSoftness, 1.0) / float(textureSize(uniShadowMap, 0).x);
    float rim = texture(uniShadowMap, vec3(coordinates.xy + vec2(radius, radius), coordinates.z)) +
                texture(uniShadowMap, vec3(coordinates.xy + vec2(-radius, radius), coordinates.z)) +
                texture(uniShadowMap, vec3(coordinates.xy + vec2(radius, -radius), coordinates.z)) +
                texture(uniShadowMap, vec3(coordinates.xy + vec2(-radius, -radius), coordinates.z));
    if (rim >= 4.0 || rim <= 0.0)
        return rim / 4.0;

    float lit = texture(uniShadowMap, coordinates);
    for (int index = 0; index < 12; ++index)
        lit += texture(uniShadowMap, vec3(coordinates.xy + ShadowDisc[index] * radius, coordinates.z));
    return lit / 13.0;
}

// How much of the light of the weapon's shadow (see uniWeaponShadowLight) reaches this pixel of the weapon or the hands,
// coming from towardsLight: 1 lit, 0 in the shadow of the stock, between on the soft edge. The map is seen along the
// light (an orthographic projection), so a point needs no division by w; its texels are about a millimeter. The point
// is moved off its surface by 2 mm (more where the light grazes it) against shadow acne, and read at 12 points of a
// disc of 3 texels (see ShadowDisc), the same for every pixel: an edge soft over a few millimeters, without grain.
float CalculateWeaponShadow(vec3 towardsLight)
{
    vec3 faceNormal = normalize(ViewNormal);
    float offset = 0.002 * (2.0 - max(dot(faceNormal, towardsLight), 0.0));
    vec3 onMap = (uniViewToWeaponShadow * vec4(ViewPosition + faceNormal * offset, 1.0)).xyz * 0.5 + 0.5;
    // The map holds the sphere round the weapon; the forearms reach out of it, and beyond its far side (z over 1) a
    // pixel was further than even the empty texels (cleared to 1), so it was in shadow everywhere: a sharp line across the
    // palm where the arm left the sphere. Brought back onto the far side, it is shaded only where the weapon is in front.
    onMap.z = min(onMap.z, 1.0);
    float texel = 1.0 / float(textureSize(uniWeaponShadowMap, 0).x);
    float lit = 0.0;
    for (int index = 0; index < 12; ++index)
        lit += texture(uniWeaponShadowMap, vec3(onMap.xy + ShadowDisc[index] * 3.0 * texel, onMap.z - 0.0005));
    return lit / 12.0;
}

// How much of the sun a point of a model sees through the level, in color (0 in a shadow, the color of the glass behind
// stained glass), at position (coordinates of the camera) on a surface facing faceNormal; probeSun where the shadow of the
// level does not reach. The probes are a meter apart: next to a cart in the shade of a roof one of them stands in the sun,
// and the cart was lit through the roof. The shadow of the level has texels of 8 cm.
vec3 CalculateLevelSun(vec3 position, vec3 faceNormal, float probeSun)
{
    if (!uniHasLevelSunShadow)
        return vec3(probeSun);

    // 12 cm off the surface (a texel and a half): the props are in the map themselves, and a point on one must not fall
    // behind its own depth there.
    vec3 onMap = (uniViewToLevelSun * vec4(position + faceNormal * 0.12, 1.0)).xyz;
    if (any(lessThan(onMap, vec3(0.0))) || any(greaterThan(onMap, vec3(1.0))))
        return vec3(probeSun);

    // A soft edge of 5 reads a texel apart, as wide as the shadow of a roof blurs anyway.
    float texel = 1.0 / float(textureSize(uniLevelSunDepth, 0).x);
    float lit = texture(uniLevelSunDepth, onMap);
    lit += texture(uniLevelSunDepth, onMap + vec3(texel, 0.0, 0.0));
    lit += texture(uniLevelSunDepth, onMap - vec3(texel, 0.0, 0.0));
    lit += texture(uniLevelSunDepth, onMap + vec3(0.0, texel, 0.0));
    lit += texture(uniLevelSunDepth, onMap - vec3(0.0, texel, 0.0));
    lit /= 5.0;
    if (lit <= 0.0)
        return vec3(0.0);
    vec3 glassColor = texture(uniLevelGlassColor, onMap.xy).rgb;
    float beforeGlass = texture(uniLevelGlassDepth, onMap);
    return lit * mix(glassColor, vec3(1.0), beforeGlass);
}

// How much of the sun is not blocked by a model that moves (see uniSunShadowMap) at position (coordinates of the camera),
// on a surface with the normal faceNormal (of the face): 1 nothing in the way, 0 a dog stands between it and the sun.
// Outside the area of the map nothing is in the way, and the last tenth of it fades to that, so the end of the area is
// not a line across the ground.
float CalculateSunShadow(vec3 position, vec3 faceNormal)
{
    if (!uniHasSunShadow)
        return 1.0;

    // Normal offset (see CalculateShadow): a texel of this map is the same size everywhere (2 cm), so a fixed 3 cm off
    // the surface keeps a dog from shading itself in stripes.
    vec3 coordinates = (uniViewToSunShadow * vec4(position + faceNormal * 0.03, 1.0)).xyz;
    vec2 fromMiddle = abs(coordinates.xy - 0.5) * 2.0;
    float edge = max(fromMiddle.x, fromMiddle.y);
    if (edge >= 1.0 || coordinates.z >= 1.0)
        return 1.0;

    // Most of the ground has no dog near it: four reads at the rim of the soft edge first, and if all four are lit, so is
    // the rest (a shadow smaller than the rim would be missed: none is, the softness is 1.5 texels). Only the pixels at
    // a shadow read all 13.
    float texel = 1.0 / float(textureSize(uniSunShadowMap, 0).x);
    float radius = max(uniShadowSoftness, 1.0) * texel;
    float rim = texture(uniSunShadowMap, vec3(coordinates.xy + vec2(radius, radius), coordinates.z)) +
                texture(uniSunShadowMap, vec3(coordinates.xy + vec2(-radius, radius), coordinates.z)) +
                texture(uniSunShadowMap, vec3(coordinates.xy + vec2(radius, -radius), coordinates.z)) +
                texture(uniSunShadowMap, vec3(coordinates.xy + vec2(-radius, -radius), coordinates.z));
    if (rim >= 4.0)
        return 1.0;

    float lit = texture(uniSunShadowMap, coordinates);
    for (int index = 0; index < 12; ++index)
        lit += texture(uniSunShadowMap, vec3(coordinates.xy + ShadowDisc[index] * radius, coordinates.z));
    lit /= 13.0;
    return mix(lit, 1.0, smoothstep(0.9, 1.0, edge));
}

// How much of the surface is still seen through the fog: 1 all of it, 0 only fog. The light from the surface is weakened
// by all the fog on its way to the eyes; the fog is densest at its base height and thins out upwards, so the way is
// integrated: the density at the eyes, times the distance, times the average of exp(-falloff * rise) along the rise
// of the way, (1 - exp(-rise)) / rise (1 on a level way). The same as Renderer::CalculateFogTransmittance.
float CalculateFogTransmittance(float distance, float pointHeight)
{
    if (uniFogDensity <= 0.0)
        return 1.0;

    float atEyes = uniFogDensity * exp(-uniFogHeightFalloff * (uniCameraHeight - uniFogBaseHeight));
    float rise = uniFogHeightFalloff * (pointHeight - uniCameraHeight);
    float average = abs(rise) > 1e-4 ? (1.0 - exp(-rise)) / rise : 1.0;
    return exp(-atEyes * distance * average);
}

// A smooth read of the fog volume across the screen (a cubic B-spline over 4 x 4 columns; along the depth linear). Read
// linearly, between the columns 12 pixels apart, the light ran in straight ramps that met at the edges of the columns:
// an edge of a beam, sharp in the volume, showed a grid of squares there. The B-spline bends smoothly through them.
// The 16 texels are read with 4 linear reads: each between two texels of the 4, at the point where the linear mix of
// the two is their two weights (g, the sum of the two weights, times the read).
vec3 SampleFogVolume(vec3 at)
{
    vec2 size = vec2(textureSize(uniFogVolume, 0).xy);
    vec2 coordinates = at.xy * size - 0.5;
    vec2 base = floor(coordinates);
    vec2 f = coordinates - base;

    // The weights of the 4 texels in a row for a point f of the way from the second to the third.
    vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0;
    vec2 w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
    vec2 w3 = f * f * f / 6.0;
    vec2 w2 = 1.0 - w0 - w1 - w3;

    vec2 g0 = w0 + w1;
    vec2 g1 = w2 + w3;
    vec2 low = (base - 0.5 + w1 / g0) / size;
    vec2 high = (base + 1.5 + w3 / g1) / size;

    return g0.y * (g0.x * texture(uniFogVolume, vec3(low.x, low.y, at.z)).rgb +
                   g1.x * texture(uniFogVolume, vec3(high.x, low.y, at.z)).rgb) +
           g1.y * (g0.x * texture(uniFogVolume, vec3(low.x, high.y, at.z)).rgb +
                   g1.x * texture(uniFogVolume, vec3(high.x, high.y, at.z)).rgb);
}

// The color of the fog between the eyes and a pixel depth meters in front of them, from the fog volume of the frame (see
// Renderer::FogVolume). Its column is where the pixel is on the screen; its slice where the depth is among the slices,
// which end at depths growing by the same factor, so the number of the slice is the logarithm of the depth, scaled
// (slice k ends at the depth of its texel center, (k + 0.5) / count). The volume holds the average light of the fog in
// front of the pixel, 1 in the open air: the fog color of the map times that is the color of the fog.
//
// Read one slice nearer than the depth: the slices read then end before the pixel. The slice the pixel is in holds the
// light of all of it, and far away a slice is meters deep: behind a wall of the chapel it reached into the sunny
// courtyard, 20 times brighter, and the walls showed boxes of light haze, a cell of the volume each, moving with the
// camera. The fog of that last slice is left out of the color only (how much fog there is, the pixel computes itself):
// a part of the way that would hardly change it.
vec3 CalculateFogColor(float depth)
{
    if (!uniHasFogVolume)
        return uniFogColor;

    float sliceCount = float(textureSize(uniFogVolume, 0).z);
    float slice = log(max(depth, 1e-3) / uniFogVolumeDepths.x) / log(uniFogVolumeDepths.y / uniFogVolumeDepths.x) *
                  (sliceCount - 1.0) - 1.0;
    vec3 at = vec3(gl_FragCoord.xy * uniInverseScreenSize, (slice + 0.5) / sliceCount);
    return uniFogColor * SampleFogVolume(at);
}

// How open the pixel is to the light from everywhere (see uniAmbientOcclusion): 1 open, less in a corner, to the power of
// the strength. The occlusion may have half the pixels of the scene each way: then the 4 texels around the pixel are blended
// as a texture would blend them, but each only as much as its depth matches the depth of the pixel. A texel of the wall
// behind the edge of a crate belongs to other surroundings, and blending it in would put a dark or light rim on the crate.
float ReadAmbientOcclusion(float depth)
{
    if (!uniHasAmbientOcclusion || IsSkipped(SkipAmbientOcclusion))
        return 1.0;

    // First the 4 texels around the pixel blended as a texture blends them, the openness and the depth alike: one read.
    // Where all 4 lie on the surface of the pixel, the blended depth is the depth of the pixel (a flat surface changes its
    // depth evenly, so the blend of the depths around a point is the depth at the point) and the blended openness is the
    // answer. Only near the edge of a nearer surface is the blended depth something between the two, and the 4 texels are
    // read apart and weighed below. Most pixels of a frame are not at an edge: they read once instead of twice.
    vec2 blended = texture(uniAmbientOcclusion, gl_FragCoord.xy * uniInverseScreenSize).rg;
    if (abs(blended.g - depth) < 0.02 * depth)
        return pow(max(blended.r, 0.0), uniAmbientOcclusionStrength);

    // Where the pixel lies among the texels: base the texel below and to the left of it, fraction how far past its center.
    // textureGather reads one channel of the 4 texels around a point, in the order (0, 1), (1, 1), (1, 0), (0, 0).
    vec2 size = vec2(textureSize(uniAmbientOcclusion, 0));
    vec2 inTexels = gl_FragCoord.xy * uniInverseScreenSize * size - 0.5;
    vec2 base = floor(inTexels);
    vec2 fraction = inTexels - base;
    vec2 between = (base + 1.0) / size;
    vec4 openness = textureGather(uniAmbientOcclusion, between, 0);
    vec4 depths = textureGather(uniAmbientOcclusion, between, 1);
    vec4 weights = vec4((1.0 - fraction.x) * fraction.y, fraction.x * fraction.y, fraction.x * (1.0 - fraction.y),
                        (1.0 - fraction.x) * (1.0 - fraction.y));

    // 1 at the same depth, down to almost nothing 10% of it apart (never 0: when no texel matches, all count alike).
    weights *= max(1.0 - abs(depths - depth) / (0.1 * depth), 1e-3);
    float open = dot(openness, weights) / dot(weights, vec4(1.0));
    return pow(max(open, 0.0), uniAmbientOcclusionStrength);
}

// A value 0..1 shown as gray on the screen as it is: Present turns linear values into sRGB, so data is turned the other
// way first (the formula of Renderer::ConvertSRGBToLinear).
vec3 ShowData(vec3 value)
{
    vec3 straight = value / 12.92;
    vec3 curved = pow((value + 0.055) / 1.055, vec3(2.4));
    return mix(curved, straight, lessThanEqual(value, vec3(0.04045)));
}

void main()
{
    // Before anything can branch: derivatives are only defined while every pixel of a 2 x 2 block runs the same code.
    TexCoordStepX = dFdx(TexCoord);
    TexCoordStepY = dFdy(TexCoord);

    mat3 textureAxes = CalculateTextureAxes();

    // The camera is at the origin: the eye is in the direction opposite to the position.
    vec3 towardsView = normalize(-ViewPosition);

    // Where the eye meets the relief, for a material with a height map. The direction to the eye goes into the axes of
    // the texture: the transpose of the axes turns the other way (they are at right angles, so it is their inverse).
    vec2 texCoord = TexCoord;
    float parallaxDepth = uniParallaxDepth * CalculateParallaxFade();
    if (parallaxDepth > 0.0)
    {
        vec3 viewInTexture = transpose(textureAxes) * towardsView;
        if (viewInTexture.z > 0.0)
            texCoord = FollowRelief(TexCoord, viewInTexture, parallaxDepth);
    }

    vec4 baseColor = Sample(uniAlbedoTexture, texCoord) * uniBaseColorFactor;

    // Green: roughness, blue: metalness (the layout of glTF).
    vec4 metalRoughness = IsSkipped(SkipSurfaceMaps) ? vec4(1.0) : Sample(uniMetalRoughnessTexture, texCoord);
    float roughness = clamp(metalRoughness.g * uniRoughnessFactor, MinimumRoughness, 1.0);
    float metalness = clamp(metalRoughness.b * uniMetalnessFactor, 0.0, 1.0);

    vec3 normal = IsSkipped(SkipSurfaceMaps) ? textureAxes[2] : CalculateSurfaceNormal(textureAxes, texCoord);

    // Still before discard: WidenRoughness takes the derivatives of the normal, which need the neighbouring pixels.
    if (uniIsSpecularAntiAliasingEnabled)
        roughness = WidenRoughness(roughness, normal);

    // Alpha testing: texels that are (almost) fully transparent are not drawn at all, as if there were no surface there.
    // Models cut shapes out of flat faces this way (glTF alphaMode "MASK"), the level its windows and grilles.
#ifndef OPAQUE
    if (baseColor.a < AlphaCutoff)
        discard;
#endif

#ifndef LIGHTMAPPED
    if (uniShadingView == ShadingViewBaseColor)
    {
        FragColor = vec4(baseColor.rgb, 1.0);
        return;
    }
    if (uniShadingView == ShadingViewNormals)
    {
        FragColor = vec4(ShowData(normal * 0.5 + 0.5), 1.0);
        return;
    }
    if (uniShadingView == ShadingViewRoughness || uniShadingView == ShadingViewMetalness)
    {
        float value = uniShadingView == ShadingViewRoughness ? roughness : metalness;
        FragColor = vec4(ShowData(vec3(value)), 1.0);
        return;
    }
    if (uniShadingView == ShadingViewHeight)
    {
        FragColor = vec4(ShowData(vec3(Sample(uniHeightTexture, texCoord).r)), 1.0);
        return;
    }
    if (uniShadingView == ShadingViewLightmapLuxels)
    {
        // A checkerboard of the luxels: every square is one luxel of the lightmap, so their size on the walls shows how
        // finely the level is lit. A face without a lightmap (a model) is one flat gray.
        vec2 luxel = floor(LightmapTexCoord * uniLightmapSize);
        float checker = mod(luxel.x + luxel.y, 2.0);
        FragColor = vec4(ShowData(vec3(0.35 + 0.4 * checker)), 1.0);
        return;
    }
    if (uniShadingView == ShadingViewFireLayers)
    {
        // Each fire of the face in its color: red, green, blue, yellow. The square roots as they are stored, so the dim
        // edge of the light of a fire still shows; a face without the light of the fires (a model) is black.
        vec4 layers = uniFireCount > 0 ? texture(uniFireLightmap, LightmapTexCoord) : vec4(0.0);
        vec3 shown = layers.r * vec3(1.0, 0.0, 0.0) + layers.g * vec3(0.0, 1.0, 0.0) + layers.b * vec3(0.0, 0.0, 1.0) +
                     layers.a * vec3(1.0, 1.0, 0.0);
        FragColor = vec4(ShowData(min(shown, 1.0)), 1.0);
        return;
    }
#endif

    float occlusion = ReadAmbientOcclusion(-ViewPosition.z);
#ifndef LIGHTMAPPED
    if (uniShadingView == ShadingViewAmbientOcclusion)
    {
        FragColor = vec4(ShowData(vec3(occlusion)), 1.0);
        return;
    }
#endif

    // The light alone: every surface white and matte, so dark textures do not hide how much light arrives. The normal map
    // stays, so the relief still catches the light.
    if (uniShadingView == ShadingViewLightOnly)
    {
        baseColor.rgb = vec3(1.0);
        metalness = 0.0;
        roughness = 1.0;
    }

    // A metal reflects its own color and scatters nothing; anything else reflects 4% and scatters the rest in its color.
    vec3 reflectance = mix(DielectricReflectance, baseColor.rgb, metalness);
    Surface surface = Surface(normal, towardsView, baseColor.rgb, reflectance, roughness, metalness);

    // The world reflected in the surface, from the reflection probes: the direction the eye ray bounces into, taken into
    // the world, how much of it the surface reflects, darkened in corners (the occlusion) and where the bounce would go
    // under the face itself (a normal map tilts the bounce into the face at a grazing angle: it would reflect the
    // inside of a wall). Without a probe here, the metal below reflects the light around it as before.
    //
    // Only a metal or what is as smooth as a puddle reflects the world: on stone or wood, even wet flagstone, its few
    // percent were a gray sheen over the colors of the texture (the plinths of the pillars looked polished). How bright the
    // reflection is gets fixed below by the light at the surface (see MatchReflectionToLight).
    vec4 mirrored = vec4(0.0);
    vec4 onScreen = vec4(0.0);
    vec3 probeLight = vec3(0.0);
    float reflectsWorld = max(metalness, 1.0 - smoothstep(RoughStart, RoughEnd, roughness));
    if (uniReflectionProbeCount > 0 && reflectsWorld > 0.0)
    {
        vec3 bounce = reflect(-towardsView, normal);
        vec3 worldPosition = (uniViewToWorld * vec4(ViewPosition, 1.0)).xyz;
        int probeIndex = FindReflectionProbe(worldPosition);
        vec4 seen = probeIndex < 0 ? vec4(0.0)
                                   : vec4(ReadReflection(probeIndex, worldPosition, normalize(mat3(uniViewToWorld) * bounce),
                                                         roughness), 1.0);
        float aboveFace = clamp(1.0 + dot(bounce, normalize(ViewNormal)), 0.0, 1.0);
        float viewDotNormal = max(dot(normal, towardsView), 1e-4);
        vec3 share = ApproximateReflectionShare(reflectance, roughness, viewDotNormal) *
                      (aboveFace * aboveFace * occlusion * reflectsWorld);
        mirrored = vec4(seen.rgb * share, seen.a);

        // The smoothest surfaces look for what they reflect on the screen first: there it is as it is now (the dogs,
        // the fires, the shots), the probes only where the screen has nothing. Not for a ray that goes back towards the
        // eyes: what it would meet faces away from them, it is not on the screen. Started 3 cm off the surface, so it
        // does not hit the surface itself.
        float screenWeight = uniHasScreenReflections ? 1.0 - smoothstep(ScreenRoughStart, ScreenRoughEnd, roughness) : 0.0;
        screenWeight *= 1.0 - smoothstep(0.4, 0.9, bounce.z);
        if (screenWeight > 0.0)
        {
            onScreen = TraceScreenReflection(ViewPosition + normalize(ViewNormal) * 0.03, bounce);
            onScreen = vec4(onScreen.rgb * share, onScreen.a * screenWeight);
        }

        // The creatures over everything else the puddle reflects: drawn for it, so read where the pixel itself is.
        if (screenWeight > 0.0 && uniMirroredCreatureCount > 0)
        {
            vec4 creature = texture(uniCreatureReflection, gl_FragCoord.xy * uniInverseScreenSize) * screenWeight;
            float covered = 1.0 - (1.0 - onScreen.a) * (1.0 - creature.a);
            vec3 seenThere = onScreen.rgb * (onScreen.a * (1.0 - creature.a)) +
                              creature.rgb * share * CreatureReflectionGain;
            onScreen = vec4(seenThere / max(covered, 1e-4), covered);
        }

        // The light the probe itself received from the side the surface faces: its most blurred level, which is about
        // the average of what it saw there, times pi (the light arriving on a face from a half of the world that is
        // that bright everywhere).
        if (probeIndex >= 0)
            probeLight = ReadReflection(probeIndex, worldPosition, normalize(mat3(uniViewToWorld) * normal), 1.0) * Pi;
    }

    vec3 color = vec3(0.0);
    if (uniUsesLightmap)
    {
        // The baked light: what arrives at this bit of the face from the static lights and the sun, already weakened by
        // the distance, the angle and whatever stands in the way. The surface scatters it in its color, like the light of
        // a lamp (the diffuse part of LightSurface: color / pi); the baked light has no direction, so it gives no
        // highlights.
        vec3 baked = IsSkipped(SkipLightmap) ? vec3(0.3) : texture(uniLightmap, LightmapTexCoord).rgb;

        // The fires flicker: the lightmap holds each at its steady light, and its layer is the light it gives here as a
        // white fire of intensity 1, its shadows included. So layer * (color * (intensity now - steady intensity)) is
        // what this bit of the face gains (or loses, when the fire is dimmer) this frame. The layer is stored as its
        // square root (finer for dim light), so it is squared back. A fire 20% brighter than its steady light adds a
        // fifth of what it gave here; its bounces stay steady (see Baking::BakedFires).
        if (uniFireCount > 0 && !IsSkipped(SkipFireFlicker))
        {
            vec4 layers = texture(uniFireLightmap, LightmapTexCoord);
            layers = layers * layers * LargestFireLight;
            for (int place = 0; place < 4; ++place)
            {
                uint fire = Fires[place];
                if (fire < uint(uniFireCount))
                    baked += layers[place] * uniFireFlickers[fire].rgb;
            }
            baked = max(baked, 0.0);
        }

        // How much of the baked light is sun (needed twice below) is not stored: the probes say how much of the sun reaches
        // this place (all of it in the courtyard, none in the hall, its edge blurred over a meter), and a surface facing
        // it so gets the light of the sun times the cosine, as the baker counts it. Read once, only for a face turned to
        // the sun.
        vec3 faceNormal = normalize(ViewNormal);
        float facing = dot(faceNormal, uniSunDirection);
        vec3 bakedSun = vec3(0.0);
        if (uniHasProbes && facing > 0.0)
        {
            vec3 worldPosition = (uniViewToWorld * vec4(ViewPosition, 1.0)).xyz;
            float sunSeen = texture(uniProbesSun, FindProbes(worldPosition)).r;
            bakedSun = min(uniProbeSunColor * (facing * sunSeen), baked);
        }

        // The shadow of a dog in the sun: the lightmap holds the sun on this bit of the face, baked without the dog, so
        // where a dog stands between it and the sun that part of the baked light is taken away again. Only where the sun
        // reaches at all: in the hall the shadow map is not read (reading it everywhere cost 2 ms of a laptop there).
        if (uniHasSunShadow && any(greaterThan(bakedSun, vec3(1e-3))) && !IsSkipped(SkipSunShadow))
        {
            vec3 taken = bakedSun * (1.0 - CalculateSunShadow(ViewPosition, faceNormal));
            baked -= taken;
            bakedSun -= taken;
        }

        // The ambient occlusion darkens the light from everywhere, not the sun: it comes from one direction, and the
        // lightmap holds its shadows already. Only the rest of the baked light is darkened.
        if (occlusion < 1.0)
            baked = bakedSun + (baked - bakedSun) * occlusion;

        // A metal scatters nothing, it reflects its surroundings in its own color: the reflection probes, or without
        // them light about as bright as the baked light (as with the probes below). Without it the iron of a gate was
        // black next to a torch, and only the spots of rust on it were lit. Anything else reflects a little too (4%,
        // more at a grazing angle), which only the probes show.
        color += baked / Pi * baseColor.rgb * (1.0 - metalness);
        color += mirrored.a > 0.0 ? mix(MatchReflectionToLight(mirrored.rgb, baked, probeLight), onScreen.rgb, onScreen.a)
                                  : baked / Pi * reflectance * metalness;
    }
#ifndef LIGHTMAPPED
    else if (uniHasProbes)
    {
        // The light probes around the pixel: where the pixel is in the world, and which way its surface faces there
        // (mat3 turns a direction without moving it). The weapon is placed relative to the eyes, in the same coordinates
        // of the camera, so this finds the probes where it really is, in front of the player.
        vec3 worldPosition = (uniViewToWorld * vec4(ViewPosition, 1.0)).xyz;
        vec3 worldNormal = normalize(mat3(uniViewToWorld) * normal);
        vec3 probeCoordinates = FindProbes(worldPosition);

        // The sun, sharp from its direction like a lamp, as much as the probes see it: none in the hall, all of it in
        // the courtyard (no shadows of its own: a dog half in a shadow is lit as the probes around it say).
        // A dog in the way of the sun shades the model (another dog, the body of one, its own legs).
        // Through the level its own shadow says, sharper than the probes (see CalculateLevelSun).
        vec3 faceNormal = normalize(ViewNormal);
        vec3 sunSeen = CalculateLevelSun(ViewPosition, faceNormal, texture(uniProbesSun, probeCoordinates).r) *
                       CalculateSunShadow(ViewPosition, faceNormal);
        if (uniWeaponShadowLight == WeaponShadowFromSun && any(greaterThan(sunSeen, vec3(0.0))))
            sunSeen *= CalculateWeaponShadow(uniSunDirection);
        color += LightSurface(surface, uniSunDirection, uniProbeSunColor * sunSeen);

        // The light from everywhere else (the sky and the faces around): a + dot(b, normal) of every color (see
        // Baking::LightProbe), in the units of the lightmap, so the surface scatters it the same way as the faces do.
        // A metal reflects its surroundings, which are about that bright. The probes are a meter apart and see past the
        // model itself: the ambient occlusion darkens the folds of its body and the ground under it.
        vec4 red = texture(uniProbesRed, probeCoordinates);
        vec4 green = texture(uniProbesGreen, probeCoordinates);
        vec4 blue = texture(uniProbesBlue, probeCoordinates);
        vec3 around = max(vec3(red.x + dot(red.yzw, worldNormal), green.x + dot(green.yzw, worldNormal),
                               blue.x + dot(blue.yzw, worldNormal)), 0.0) * occlusion * uniAmbientScale;
        color += around / Pi * baseColor.rgb * (1.0 - metalness);
        color += mirrored.a > 0.0 ? mix(MatchReflectionToLight(mirrored.rgb, around, probeLight), onScreen.rgb, onScreen.a)
                                  : around / Pi * reflectance * metalness;
    }
    else
    {
        // The sun: the same light everywhere, from one direction.
        color += LightSurface(surface, uniSunDirection, uniSunColor);
    }
#endif

    // The lamps of the level, every one for every pixel (forward rendering). A lamp whose light does not reach the pixel
    // (out of its range) or that is behind the surface adds nothing, so its lighting is skipped: in a room most lamps
    // are one or the other for most pixels. Neighbouring pixels mostly skip the same lamps, so the GPU, which runs
    // neighbouring pixels together, really saves the work.
    // The static lights are already in the lightmap of a face of the level; they come after the dynamic ones in the
    // buffer, so such a face stops at the dynamic ones and does not even read the others.
    // A model goes only through the lights that reach it (see uniLampList).
#ifdef LIGHTMAPPED
    const bool hasLampList = false;
    int lampCount = uniDynamicLightCount;
#else
    bool hasLampList = uniLampListCount >= 0;
    int lampCount = hasLampList ? uniLampListCount : uniUsesLightmap ? uniDynamicLightCount : uniLightCount;
#endif
    if (IsSkipped(SkipLamps))
        lampCount = 0;
    for (int index = 0; index < lampCount; ++index)
    {
        int lampIndex = hasLampList ? uniLampList[index] : index;
        Light lamp = uniLights[lampIndex];

        vec3 toLamp = lamp.positionAndRange.xyz - ViewPosition;
        float range = lamp.positionAndRange.w;
        if (dot(toLamp, toLamp) >= range * range || dot(toLamp, normal) <= 0.0)
            continue;

        vec3 towardsLight;
        vec3 light = ReachLight(lamp, ViewPosition, towardsLight);

        // Outside the cone of a spot no light arrives: nothing to light, and no shadow to read (most of the screen is
        // outside the cone of the flashlight; its 13 reads of the shadow map for every pixel cost a third of the frame).
        if (light == vec3(0.0))
            continue;

        // The flashlight: what stands between it and the surface throws a shadow (see CalculateShadow).
        if (lamp.innerCosine.y > 0.5)
            light *= CalculateShadow(ViewPosition, normalize(ViewNormal), towardsLight, length(toLamp));

#ifndef LIGHTMAPPED
        // The lamp that lights the weapon in the hands most: the weapon and the hands shade each other from it.
        if (lampIndex == uniWeaponShadowLight)
            light *= CalculateWeaponShadow(towardsLight);
#endif

        color += LightSurface(surface, towardsLight, light);
    }

    // The light from everywhere, so the side away from the sun is not black: the scattered color, and for a metal the
    // color of its reflection (it would reflect its surroundings, which are about that bright).
    // A face of the level with a lightmap has the real light from everywhere baked into it (the sky it sees, the light
    // other faces reflect), so it takes none of this weak one; nor does a model lit by the probes, which hold it too.
#ifndef LIGHTMAPPED
    if (!uniUsesLightmap && !uniHasProbes)
        color += uniAmbientColor * occlusion * (baseColor.rgb * (1.0 - metalness) + reflectance * metalness);
#endif

    // The view of the light alone shows only what arrives: nothing the surface gives off, no fog in front of it.
    if (uniShadingView == ShadingViewLightOnly)
    {
        FragColor = vec4(color, baseColor.a);
        return;
    }

    // Light the surface gives off itself, added on top: no light makes it brighter or darker.
    color += Sample(uniEmissiveTexture, texCoord).rgb * uniEmissiveFactor;

    // Stained glass glows with the light that falls on its back: the sun and the sky outside a window shine through it
    // into the dark hall, so it is as bright as the patch of light it throws on the floor (the bake sends the same light
    // through it, see Baking::BakeScene::faceTransmittances).
    if (uniTransmission > 0.0 && uniHasProbes)
    {
        // The light on the back of the pane, as on a surface facing away from this side: measured by the probes a little
        // behind it (GlassBackDistance) with the normal turned around. The face's own normal, not the one of the normal
        // map: the light behind does not care about the relief of this side.
        vec3 faceNormal = normalize(ViewNormal);
        vec3 worldBack = -normalize(mat3(uniViewToWorld) * faceNormal);
        vec3 worldPosition = (uniViewToWorld * vec4(ViewPosition, 1.0)).xyz;
        vec3 probeCoordinates = FindProbes(worldPosition + worldBack * GlassBackDistance);

        // The sun on the back (the units of the lightmap: the light arriving, already times how much the back faces it)
        // and the light from everywhere else there (see the probes above).
        float sunSeen = texture(uniProbesSun, probeCoordinates).r;
        vec3 behind = uniProbeSunColor * sunSeen * max(dot(-faceNormal, uniSunDirection), 0.0);
        vec4 red = texture(uniProbesRed, probeCoordinates);
        vec4 green = texture(uniProbesGreen, probeCoordinates);
        vec4 blue = texture(uniProbesBlue, probeCoordinates);
        behind += max(vec3(red.x + dot(red.yzw, worldBack), green.x + dot(green.yzw, worldBack),
                           blue.x + dot(blue.yzw, worldBack)), 0.0);

        // What comes through: every texel lets through its own color, the whole picture made as bright as the
        // transmission in the brightest color of its average (the smallest mipmap level, 1 x 1 texel, is the average
        // of the texture), as the bake does. The glass scatters it to all sides like a matte surface: / pi.
        vec3 average = textureLod(uniAlbedoTexture, vec2(0.5), 16.0).rgb;
        float brightest = max(max(average.r, average.g), max(average.b, 0.001));
        vec3 passed = baseColor.rgb * (uniTransmission / brightest);
        color += passed * behind / Pi;
    }

    // Last, the fog between the surface and the eyes: what is not seen of the surface is the color of the fog.
    if (!IsSkipped(SkipFog))
    {
        float seen = CalculateFogTransmittance(length(ViewPosition), WorldHeight);
        color = mix(CalculateFogColor(-ViewPosition.z), color, seen);
    }

    // A broken number (NaN, or infinity) never leaves the shader: the bloom would spread one such pixel over a rectangle
    // of the screen, and the eye adaptation over all of it. The view of broken numbers paints them magenta instead, and
    // dims the rest, so they are found.
    bool isBroken = any(isnan(color)) || any(isinf(color));
    if (uniShadingView == ShadingViewNotANumber)
        color = isBroken ? vec3(1.0, 0.0, 1.0) : min(color, vec3(1.0)) * 0.2;
    else if (isBroken)
        color = vec3(0.0);

    FragColor = vec4(color, baseColor.a);
}
