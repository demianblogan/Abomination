#version 460 core

// Writes the scene onto the screen. The scene is drawn into an HDR framebuffer in linear values (proportional to the
// amount of light); the screen expects sRGB numbers, so every pixel is converted here (see Renderer::SceneFramebuffer).

layout(binding = 0) uniform sampler2D uniSceneColor;

// The brightness multiplier (2 to the power of the exposure stops of the Renderer window) and the tone mapping: the value
// of Renderer::ToneMapping.
layout(location = 0) uniform float uniExposure;
layout(location = 1) uniform int uniToneMapping;

// 1 / the size of the screen in pixels: where a pixel of the screen lies on the scene (0..1).
layout(location = 2) uniform vec2 uniInverseScreenSize;

// Eye adaptation (see Renderer::EyeAdaptation): when it is on, the exposure it has reached, in stops, is added to the
// stops of the Renderer window, which then work as a correction on top ("a little brighter than the eye would see").
// It is read straight from the buffer EyeAdaptation.comp writes: the number never travels to the CPU and back.
layout(location = 3) uniform bool uniUsesEyeAdaptation;
layout(std430, binding = 4) readonly buffer Exposure
{
    float adaptedStops;
    float targetStops;
    float averageStops;
    float unused;
} uniEyeAdaptation;

// The glow of bloom (see Renderer::Bloom): the first level of its chain, half the size of the scene, and how much of it is
// mixed into the scene (0: none, the texture is then not bound and not read).
layout(binding = 1) uniform sampler2D uniBloom;
layout(location = 4) uniform float uniBloomStrength;

// The color grade (see Renderer::ColorGrade): a table of 32 x 32 x 32 graded colors, the sRGB color itself the place to
// read (red along x, green along y, blue along z), and whether there is one.
layout(binding = 2) uniform sampler3D uniColorGrade;
layout(location = 5) uniform bool uniHasColorGrade;
const float ColorGradeTableSize = 32.0;

// The look of film (see Renderer::FilmSettings): how much darker the corners are, how strong the grain is (0: none), and
// the number of the frame, so the grain is new every frame.
layout(location = 6) uniform float uniVignetteStrength;
layout(location = 7) uniform float uniGrainStrength;
layout(location = 8) uniform int uniFrame;

// Chromatic aberration after a blow: how far apart red and blue are moved at the corners, of the size of the screen (0:
// none).
layout(location = 9) uniform float uniChromaticAberration;

// Whether FXAA follows (see Fxaa.frag): then the brightness of the shown color goes into alpha, where FXAA reads it, and
// the grain (uniGrainStrength 0 here) is added by FXAA after the smoothing.
layout(location = 10) uniform bool uniIsForFxaa;

// The screen blurred behind the weapon wheel (0 not at all, 1 fully): a small level of the chain of bloom (uniBlurLevel),
// times uniBlurScale, the inverse of the number of blurs summed in it.
layout(location = 11) uniform float uniScreenBlur;
layout(location = 12) uniform float uniBlurLevel;
layout(location = 13) uniform float uniBlurScale;

// How strongly the scene is sharpened as it is read (0 not at all, 1 the most): after temporal anti-aliasing, at the size
// of the screen (see Renderer::TemporalAntiAliasing). The same as the second pass of FSR (FsrSharpen.frag), here in one
// pass with the rest.
layout(location = 14) uniform float uniSharpness;

const int ToneMappingNone = 0;
const int ToneMappingACES = 1;
const int ToneMappingHillACES = 2;
const int ToneMappingAgX = 3;

layout(location = 0) out vec4 FragColor;

// A linear value (0..1) as an sRGB number, by the exact formula of the standard (the same as
// Renderer::ConvertLinearToSRGB): a short straight piece near black, then a power of 1/2.4.
vec3 ConvertLinearToSRGB(vec3 color)
{
    vec3 straight = color * 12.92;
    vec3 curved = 1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055;
    return mix(curved, straight, lessThanEqual(color, vec3(0.0031308)));
}

// The ACES filmic curve as approximated by Krzysztof Narkowicz (2015): fits any brightness into 0..1. Bright values are
// pressed together more and more and never reach a hard edge (1.0 -> 0.80, 2.0 -> 0.91, 4.0 -> 0.97); the middle is lifted
// (0.18 -> 0.27) and the deepest shadows pushed down (0.02 -> 0.01): an S-shaped curve, more contrast. It is applied to
// red, green and blue apart, so a color whose channels differ gets them pulled further apart: colors look more
// saturated, and their hue moves a little (the olive of the moss towards yellow). That is the look of this curve.
vec3 ApplyACES(vec3 color)
{
    vec3 numerator = color * (2.51 * color + 0.03);
    vec3 denominator = color * (2.43 * color + 0.59) + 0.14;
    return clamp(numerator / denominator, 0.0, 1.0);
}

// ACES as fitted by Stephen Hill (BakingLab, MIT license), closer to the real ACES than the curve above: the colors go into
// the working space of ACES (a matrix), through a fit of its two transforms (the "look" and the one for an sRGB screen),
// and back. It is applied to the mix of the channels, not to each alone: bright colors keep their hue better and go
// less yellow; the whole picture is a little darker. GLSL fills a mat3 by columns, so the rows of the published
// matrices are written here as columns.
vec3 ApplyHillACES(vec3 color)
{
    const mat3 InputMatrix = mat3(0.59719, 0.07600, 0.02840,
                                  0.35458, 0.90834, 0.13383,
                                  0.04823, 0.01566, 0.83777);
    const mat3 OutputMatrix = mat3(1.60475, -0.10208, -0.00327,
                                   -0.53108, 1.10813, -0.07276,
                                   -0.07367, -0.00605, 1.07602);
    vec3 v = InputMatrix * color;
    vec3 numerator = v * (v + 0.0245786) - 0.000090537;
    vec3 denominator = v * (0.983729 * v + 0.4329510) + 0.238081;
    return clamp(OutputMatrix * (numerator / denominator), 0.0, 1.0);
}

// AgX (Troy Sobotka, the default of Blender 4; this short form by Benjamin Wrensch): the colors are first mixed a little
// towards each other (a matrix), so a very bright color goes to white instead of staying saturated: a flame burns
// white-yellow at its core, like in a photograph. Then the brightness becomes stops (log2) between -12.5 and +4,
// fitted into 0..1, and an S-curve (a polynomial fit) gives the contrast. Finally the mix is undone and the result
// is turned back into linear values (the power 2.2).
vec3 ApplyAgX(vec3 color)
{
    const mat3 InsetMatrix = mat3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,
                                  0.0784335999999992, 0.878468636469772, 0.0784336,
                                  0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const mat3 OutsetMatrix = mat3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,
                                   -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
                                   -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    const float MinimumStops = -12.47393;
    const float MaximumStops = 4.026069;

    vec3 v = InsetMatrix * color;
    v = clamp(log2(max(v, vec3(1e-10))), MinimumStops, MaximumStops);
    v = (v - MinimumStops) / (MaximumStops - MinimumStops);

    vec3 v2 = v * v;
    vec3 v4 = v2 * v2;
    v = 15.5 * v4 * v2 - 40.14 * v4 * v + 31.96 * v4 - 6.868 * v2 * v + 0.4298 * v2 + 0.1191 * v - 0.00232;

    return pow(clamp(OutsetMatrix * v, 0.0, 1.0), vec3(2.2));
}

// A number from 0 to 1 for a pixel and a frame that looks random, with no pattern to see even when it changes every
// frame: the bits of the numbers stirred by a PCG hash (Jarzynski and Olano, "Hash Functions for GPU Rendering", 2020),
// three times, every time with the result of the one before.
float CalculateGrainNoise(uvec2 pixel, uint frame)
{
    uint state = pixel.x + 4096u * pixel.y;
    for (int round = 0; round < 3; ++round)
    {
        state = state * 747796405u + 2891336453u + (round == 0 ? frame * 1013u : 0u);
        uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
        state = (word >> 22u) ^ word;
    }
    return float(state) / 4294967295.0;
}

// A number from 0 to 1 for every pixel, as if random, but a fixed pattern: interleaved gradient noise (Jorge Jimenez,
// "Next Generation Post Processing in Call of Duty: Advanced Warfare", 2014). Neighboring pixels get very different
// numbers, so the pattern is too fine for the eye to see.
float CalculatePixelNoise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

// As FsrSharpen.frag: the most a pixel is pushed from its neighbours. More would ring.
const float SharpenLimit = 0.25 - 1.0 / 16.0;

// A bright color pressed into 0..1 by its brightest channel, and back: the sharpening keeps its result inside 0..1 (see
// Sharpen), and the scene is brighter than 1 (as in TemporalAntiAliasing.comp).
vec3 Compress(vec3 color)
{
    return color / (1.0 + max(max(color.r, color.g), color.b));
}

vec3 Uncompress(vec3 color)
{
    return color / max(1.0 - max(max(color.r, color.g), color.b), 1e-4);
}

// The scene at a texel, sharpened against its four neighbours (RCAS of FSR 1, see FsrSharpen.frag for the weights):
//    b
//  d e f
//    h
vec3 Sharpen(ivec2 texel)
{
    ivec2 last = textureSize(uniSceneColor, 0) - 1;
    vec3 b = Compress(texelFetch(uniSceneColor, min(texel + ivec2(0, 1), last), 0).rgb);
    vec3 d = Compress(texelFetch(uniSceneColor, max(texel - ivec2(1, 0), ivec2(0)), 0).rgb);
    vec3 e = Compress(texelFetch(uniSceneColor, texel, 0).rgb);
    vec3 f = Compress(texelFetch(uniSceneColor, min(texel + ivec2(1, 0), last), 0).rgb);
    vec3 h = Compress(texelFetch(uniSceneColor, max(texel - ivec2(0, 1), ivec2(0)), 0).rgb);

    vec3 lowest = min(min(b, d), min(f, h));
    vec3 highest = max(max(b, d), max(f, h));
    vec3 towardsBlack = min(lowest, e) / max(4.0 * highest, vec3(1e-5));
    vec3 towardsWhite = (1.0 - max(highest, e)) / min(4.0 * lowest - 4.0, vec3(-1e-5));
    vec3 lobes = max(-towardsBlack, towardsWhite);
    float weight = max(-SharpenLimit, min(max(lobes.r, max(lobes.g, lobes.b)), 0.0)) * uniSharpness;
    // Never darker than the darkest of the five nor brighter than the brightest: next to a tiny bright light (a far
    // lantern) the bright neighbour would push a pixel almost black, a dark rim round it.
    vec3 sharpened = (e + weight * (b + d + f + h)) / (4.0 * weight + 1.0);
    return Uncompress(clamp(sharpened, min(lowest, e), max(highest, e)));
}

void main()
{
    // The scene under this pixel of the screen, at the same place of both (0..1). The scene may be drawn smaller than the
    // screen (see Renderer::RenderSettings::renderScale): its texels are blended then, a smooth stretch. At the same size
    // the middle of a pixel is the middle of its texel, and it is read exactly, nothing blended.
    vec2 coordinates = gl_FragCoord.xy * uniInverseScreenSize;
    vec3 color = uniSharpness > 0.0 ? Sharpen(ivec2(gl_FragCoord.xy)) : texture(uniSceneColor, coordinates).rgb;

    // Chromatic aberration: red is read from a little further out from the middle, blue from a little further in, green
    // where it is. In the middle nothing moves; towards the edges the colors of every edge come apart into a red and a
    // blue fringe. The way from the middle is half the screen at the corners, so the shift there is the whole strength.
    if (uniChromaticAberration > 0.0)
    {
        vec2 shift = (coordinates - 0.5) * 2.0 * uniChromaticAberration;
        color.r = texture(uniSceneColor, coordinates - shift).r;
        color.b = texture(uniSceneColor, coordinates + shift).b;
    }

    // The blur behind the weapon wheel: the whole picture, its colors as they are, only spread.
    if (uniScreenBlur > 0.0)
        color = mix(color, textureLod(uniBloom, coordinates, uniBlurLevel).rgb * uniBlurScale, uniScreenBlur);

    // The glow, mixed in, not added: the light stays as much as it was, a part of it only spread around. Before the
    // exposure, in the light of the scene itself, so a flame glows as much in the dark hall as in the courtyard.
    if (uniBloomStrength > 0.0)
        color = mix(color, textureLod(uniBloom, coordinates, 0.0).rgb, uniBloomStrength);

    // The vignette: darker towards the corners, the distance from the middle measured in the same units across and up
    // (so the dark falls off in a circle, not in an ellipse stretched by the wide screen), 1 at a corner. Squared, it
    // stays light over most of the screen and darkens near the edges, like the lens of a camera. In the light of the scene,
    // before the exposure: a lens lets less light through at its edge.
    if (uniVignetteStrength > 0.0)
    {
        vec2 fromMiddle = (coordinates - 0.5) * vec2(uniInverseScreenSize.y / uniInverseScreenSize.x, 1.0);
        float corner = length(vec2(0.5 * uniInverseScreenSize.y / uniInverseScreenSize.x, 0.5));
        float distance = length(fromMiddle) / corner;
        color *= 1.0 - uniVignetteStrength * distance * distance;
    }

    // Exposure first, like the shutter of a camera, then the scene is fitted into the 0..1 the screen shows. The stops of
    // the eye become a multiplier the same way as those of the window: +1 stop = x2.
    color *= uniExposure;
    if (uniUsesEyeAdaptation)
        color *= exp2(uniEyeAdaptation.adaptedStops);
    if (uniToneMapping == ToneMappingACES)
        color = ApplyACES(color);
    else if (uniToneMapping == ToneMappingHillACES)
        color = ApplyHillACES(color);
    else if (uniToneMapping == ToneMappingAgX)
        color = ApplyAgX(color);
    else
        color = clamp(color, 0.0, 1.0);

    // Dithering: the screen shows only 256 steps of every color, and in a slow dark gradient (a corner fading into the
    // dark) the steps are seen as stripes. A tiny noise of about one step, different in every pixel, mixes the two
    // steps next to each other where the real value lies between them: the eye averages them into the value between,
    // and the stripes are gone. Two noises added give a triangle-shaped spread around 0 (-1..+1 step, mostly near 0),
    // which hides the stripes best for the least noise.
    const float StepSize = 1.0 / 255.0;
    float noise = CalculatePixelNoise(gl_FragCoord.xy) + CalculatePixelNoise(gl_FragCoord.xy + vec2(59.0, 83.0)) - 1.0;
    vec3 shown = ConvertLinearToSRGB(color);

    // The grade, looked up: the entries of the table lie in the middles of its texels, 0 in the middle of the first and 1
    // in the middle of the last, so 0..1 is squeezed into those middles (without it the colors near 0 and 1 would be
    // blended with the edge and the darks would come out wrong).
    if (uniHasColorGrade)
        shown = texture(uniColorGrade, shown * ((ColorGradeTableSize - 1.0) / ColorGradeTableSize) +
                                           0.5 / ColorGradeTableSize).rgb;

    // Film grain, after everything else, as a film is grained whatever was filmed: the same for red, green and blue (the
    // grain changes the brightness, not the color), strongest in the middle tones and less towards white, where a film
    // is saturated with silver, and towards black (the darkest corners stay calm).
    if (uniGrainStrength > 0.0)
    {
        float brightness = dot(shown, vec3(0.2126, 0.7152, 0.0722));
        float amount = uniGrainStrength * (0.4 + 2.4 * brightness * (1.0 - brightness));
        shown += (CalculateGrainNoise(uvec2(gl_FragCoord.xy), uint(uniFrame)) - 0.5) * 2.0 * amount;
    }

    shown += noise * StepSize;
    FragColor = vec4(shown, uniIsForFxaa ? dot(clamp(shown, 0.0, 1.0), vec3(0.299, 0.587, 0.114)) : 1.0);
}
