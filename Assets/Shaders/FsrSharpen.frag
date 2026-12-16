#version 460 core

// FSR 1 upscaling, its second pass: RCAS, "robust contrast adaptive sharpening" (AMD FidelityFX Super Resolution 1.0,
// 2021, MIT license; written out here after ffx_fsr1.h). After FsrUpscale.frag (EASU) the picture is the size of the
// screen but still a little soft. RCAS sharpens it: every pixel is pushed away from the average of its 4 neighbours
// (a plus: above, left, right, below), as much as it can be without any channel going beyond 0..1. So a pixel among
// similar ones (a smooth wall) is sharpened fully, and one beside a hard edge only a little: no bright halos.
//
// With Renderer::Upscaling::Sharpened the picture is still the size of the scene, smaller than the screen: the reads blend
// the 4 texels nearest to the pixel and its neighbours (bilinear), so the picture is stretched and sharpened in one pass.
// After EASU the picture is the size of the screen, and the same reads hit the centers of its texels: each reads one.
//
// Then the film grain (see Present.frag), which must not be stretched or sharpened.

layout(binding = 0) uniform sampler2D uniPicture;

// How strong the sharpening is: 1 the most, 0.5 a stop less, and so on (2 to the power of -the stops of the Renderer
// window).
layout(location = 0) uniform float uniSharpness;

// The film grain: its strength (0 none) and the number of the frame.
layout(location = 1) uniform float uniGrainStrength;
layout(location = 2) uniform int uniFrame;

// 1 / the size of the screen in pixels: where a pixel and its neighbours are on the picture (0..1 across it).
layout(location = 3) uniform vec2 uniInverseScreenSize;

layout(location = 0) out vec4 FragColor;

// The most a pixel is pushed from its neighbours: a weight of -(1/4 - 1/16) each. More would ring.
const float SharpenLimit = 0.25 - 1.0 / 16.0;

// The same hash as CalculateGrainNoise of Present.frag (PCG, Jarzynski and Olano 2020): random for a pixel and a frame.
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

void main()
{
    // The pixel and its neighbours a pixel of the screen apart (the edge of the picture repeats its last texels):
    //    b
    //  d e f
    //    h
    vec2 at = gl_FragCoord.xy * uniInverseScreenSize;
    vec2 step = uniInverseScreenSize;
    vec3 b = texture(uniPicture, at + vec2(0.0, step.y)).rgb;
    vec3 d = texture(uniPicture, at - vec2(step.x, 0.0)).rgb;
    vec3 e = texture(uniPicture, at).rgb;
    vec3 f = texture(uniPicture, at + vec2(step.x, 0.0)).rgb;
    vec3 h = texture(uniPicture, at - vec2(0.0, step.y)).rgb;

    // The result is (e + w (b + d + f + h)) / (1 + 4 w) with a negative weight w. The largest w (most negative) that keeps
    // every channel inside 0..1: towards 0, the darkest neighbour limits it (lowest / (4 highest)); towards 1, the
    // brightest ((1 - highest) / (4 lowest - 4)). The smaller of the two over the channels, at most the limit.
    vec3 lowest = min(min(b, d), min(f, h));
    vec3 highest = max(max(b, d), max(f, h));
    vec3 towardsBlack = min(lowest, e) / max(4.0 * highest, vec3(1e-5));
    vec3 towardsWhite = (1.0 - max(highest, e)) / min(4.0 * lowest - 4.0, vec3(-1e-5));
    vec3 lobes = max(-towardsBlack, towardsWhite);
    float weight = max(-SharpenLimit, min(max(lobes.r, max(lobes.g, lobes.b)), 0.0)) * uniSharpness;

    vec3 color = (e + weight * (b + d + f + h)) / (4.0 * weight + 1.0);

    // The film grain, as Present.frag adds it when nothing follows it (see there).
    if (uniGrainStrength > 0.0)
    {
        float brightness = dot(color, vec3(0.2126, 0.7152, 0.0722));
        float amount = uniGrainStrength * (0.4 + 2.4 * brightness * (1.0 - brightness));
        color += (CalculateGrainNoise(uvec2(gl_FragCoord.xy), uint(uniFrame)) - 0.5) * 2.0 * amount;
    }

    FragColor = vec4(color, 1.0);
}
