#version 460 core

// The texture of a sprite tinted by its color. The blending (see Renderer::SpriteBlend) mixes it with what is behind.
// The fog between the sprite and the eyes covers it like any surface (see Lit.frag).
//
// Defined SOLID (the variant "Shaders/Sprite#SOLID", for a leaf in the wind) nothing is mixed: the texels are there or
// not, and how far the pixel moved with the sprite is written too (see Renderer::SpriteBlend::Solid).

layout(location = 0) in vec2 TexCoord;
layout(location = 1) in vec4 Color;
layout(location = 2) in float ViewDistance;
layout(location = 3) in float WorldHeight;
layout(location = 4) in float ViewDepth;
layout(location = 5) in vec3 WorldPosition;

layout(binding = 0) uniform sampler2D uniAlbedoTexture;

// The fog (see Renderer::Fog; density 0: no fog) and the height of the eyes in the world.
layout(location = 3) uniform vec3 uniFogColor;
layout(location = 4) uniform float uniFogDensity;
layout(location = 5) uniform float uniFogHeightFalloff;
layout(location = 6) uniform float uniFogBaseHeight;
layout(location = 7) uniform float uniCameraHeight;

// Whether the sprites drawn now add their light (fire, sparks) instead of covering what is behind (smoke, blood).
layout(location = 8) uniform bool uniIsAdditive;

// The fog volume of the frame, so the fog in front of a sprite is as bright as the fog in front of the world (see
// CalculateFogColor): whether there is one, 1 / the size of the scene in pixels, the depths of its first and last slices.
layout(binding = 11) uniform sampler3D uniFogVolume;
layout(location = 9) uniform bool uniHasFogVolume;
layout(location = 10) uniform vec2 uniInverseScreenSize;
layout(location = 11) uniform vec2 uniFogVolumeDepths;

// The light probes of the level (see Renderer::LightProbeVolume and Lit.frag), which light the sprites that cover (marks,
// blood, smoke): whether there are any, where a point of the world is in their textures, and the light of the sun.
layout(binding = 6) uniform sampler3D uniProbesRed;
layout(binding = 7) uniform sampler3D uniProbesGreen;
layout(binding = 8) uniform sampler3D uniProbesBlue;
layout(binding = 9) uniform sampler3D uniProbesSun;
layout(location = 12) uniform bool uniHasProbes;
layout(location = 13) uniform vec3 uniProbeCorner;
layout(location = 14) uniform vec3 uniProbeScale;
layout(location = 15) uniform vec3 uniProbeSunColor;

// The two grids of probes (see Renderer::LightProbeVolume): the fine one over the area of the fights, the coarse one over
// the whole level, stacked one after the other along z in the same textures. uniProbeCorner and uniProbeScale find a
// point in the fine one (in texels: (point - corner) * scale), these in the coarse one; the sizes of both in texels (the
// coarse one 0 when there is none).
layout(location = 16) uniform vec3 uniProbeCoarseCorner;
layout(location = 17) uniform vec3 uniProbeCoarseScale;
layout(location = 18) uniform vec3 uniProbeFineSize;
layout(location = 19) uniform vec3 uniProbeCoarseSize;

// The exposure Present multiplies the scene by, to divide the sprite by, so it looks the same on the screen however bright
// the frame is (see Renderer::ScreenExposure): the multiplier of the Renderer window (0: nothing is divided), and the
// exposure eye adaptation has reached, in stops, read from its buffer (the same as in Present.frag).
layout(location = 20) uniform float uniExposureToCancel;
layout(location = 21) uniform bool uniCancelsEyeAdaptation;
layout(std430, binding = 4) readonly buffer Exposure
{
    float adaptedStops;
    float targetStops;
    float averageStops;
    float unused;
} uniEyeAdaptation;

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

const float Pi = 3.14159265;

layout(location = 0) out vec4 FragColor;

#ifdef SOLID
// The same as in ShadowDepth.frag: where this point of the sprite was minus where it is, both seen by the camera of the
// frame before, in 0..1 of the screen.
layout(location = 6) in vec4 PlaceNow;
layout(location = 7) in vec4 PlaceBefore;
layout(location = 1) out vec2 ObjectMotion;

// Lower than the 0.5 of Lit.frag: in the smaller copies of the texture a thin twig is mostly holes, and must not vanish.
const float AlphaCutoff = 0.35;
#endif

// An sRGB number (0..1) as a linear value, by the exact formula of the standard (the same as
// Renderer::ConvertSRGBToLinear): the colors given in the code are sRGB, the way they were picked, but the scene is drawn
// in linear values.
vec3 ConvertSRGBToLinear(vec3 color)
{
    vec3 straight = color / 12.92;
    vec3 curved = pow((color + 0.055) / 1.055, vec3(2.4));
    return mix(curved, straight, lessThanEqual(color, vec3(0.04045)));
}

// The same as in Lit.frag (and Renderer::CalculateFogTransmittance): how much of the sprite is still seen through the fog.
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

// The same as in Lit.frag:
// The color of the fog between the eyes and a pixel depth meters in front of them, from the fog volume of the frame (see
// Renderer::FogVolume). Its column is where the pixel is on the screen; its slice where the depth is among the slices,
// which end at depths growing by the same factor, so the number of the slice is the logarithm of the depth, scaled
// (slice k ends at the depth of its texel center, (k + 0.5) / count). The volume holds the average light of the fog in
// front of the pixel, 1 in the open air: the fog color of the map times that is the color of the fog.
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

void main()
{
    // The texture is sRGB and read as linear values (see Renderer::TextureEncoding); the tint is converted here.
    vec4 color = texture(uniAlbedoTexture, TexCoord) * vec4(ConvertSRGBToLinear(Color.rgb), Color.a);

    // Fully transparent pixels change nothing on the screen; throwing them away saves the work of blending them.
#ifdef SOLID
    if (color.a < AlphaCutoff)
        discard;
    color.a = 1.0;
    ObjectMotion = (PlaceBefore.xy / PlaceBefore.w - PlaceNow.xy / PlaceNow.w) * 0.5;
#else
    if (color.a < 0.01)
        discard;
#endif

    // A sprite that covers is lit like the surfaces around it, by the light probes: its texture is the color it reflects
    // (as the base color of a surface), times the light that arrives there, divided by pi as a matte surface scatters
    // it (see Lit.frag). Drawn in their own colors, the marks of the shots were bright spots on the dark walls of the
    // hall. A sprite has no normal, so the light from all around is taken (a of the probes, the average over all
    // directions), and the sun as on a surface turned half towards it. Sprites of light (flames, sparks) give light and
    // stay as they are. Without probes (a level not baked yet) every sprite keeps its color.
    if (!uniIsAdditive && uniHasProbes)
    {
        vec3 probeCoordinates = FindProbes(WorldPosition);
        vec3 around = vec3(texture(uniProbesRed, probeCoordinates).x, texture(uniProbesGreen, probeCoordinates).x,
                           texture(uniProbesBlue, probeCoordinates).x);
        float sunSeen = texture(uniProbesSun, probeCoordinates).r;
        color.rgb *= max(around, 0.0) / Pi + uniProbeSunColor * (0.5 * sunSeen / Pi);
    }

    // A sprite that covers takes the color of the fog where it is not seen; a sprite of light only grows dimmer: the fog
    // in front of a flame hides its light, it does not paint the flame green.
    float seen = CalculateFogTransmittance(ViewDistance, WorldHeight);
    color.rgb = uniIsAdditive ? color.rgb * seen
                              : mix(CalculateFogColor(ViewDepth), color.rgb, seen);

    // Divided by the exposure Present will multiply it by: on the screen it comes out at its own color, in the dark hall
    // (where the eye has opened up and multiplies everything by much more than 1) as in the courtyard. Only a sprite that
    // covers: a sprite of light (the muzzle flash) is light in the scene and is exposed like it.
    if (uniExposureToCancel > 0.0 && !uniIsAdditive)
    {
        float exposure = uniExposureToCancel * (uniCancelsEyeAdaptation ? exp2(uniEyeAdaptation.adaptedStops) : 1.0);
        color.rgb /= max(exposure, 1e-4);
    }

    // A broken number (NaN, infinity) is drawn as nothing: blended into the scene it would make a black hole there, and
    // the bloom would spread it (see the end of Lit.frag).
    if (any(isnan(color)) || any(isinf(color)))
        color = vec4(0.0);
    FragColor = color;
}
