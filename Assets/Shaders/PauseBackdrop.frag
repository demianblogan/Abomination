#version 460 core

// The level behind the pause menu (see Renderer::PauseBackdrop): the frame on the screen when the game was paused, in
// the sRGB values of the screen. Two uses of one shader:
//   blur  a picture a quarter of the screen's size blurred one way (across or down) by a bell of 9 taps; the pause
//         blurs across, then down, twice, once per pause;
//   draw  the kept frame onto the screen: sharp, giving way, as the dark of the menu comes in, to its blur, paler,
//         darker, darker still towards the corners.

layout(location = 0) uniform int uniMode;
// 1 / the size in pixels of the picture drawn into.
layout(location = 1) uniform vec2 uniInverseSize;
// The way of the blur: (1, 0) across, (0, 1) down.
layout(location = 2) uniform vec2 uniDirection;
// 0..1: how far the dark of the menu has come.
layout(location = 3) uniform float uniDarkening;

layout(binding = 0) uniform sampler2D uniFrame;
layout(binding = 1) uniform sampler2D uniBlurred;

out vec4 outColor;

const int BlurMode = 0;

// The blurred frame: grey kept by this much (the rest of its color taken away), as bright as this; the corners darker
// still, by up to VignetteStrength, from VignetteStart of the distance to them.
const float Paleness = 0.55;
const float Brightness = 0.42;
const float VignetteStrength = 0.6;
const float VignetteStart = 0.3;

// A bell of 9 taps (a binomial one) read in 5: between two pixels bilinear filtering reads both at once, weighted by
// where it reads, so a tap either side of the middle stands for two pixels (the weights add up to 1).
const float Offsets[3] = float[](0.0, 1.3846153846, 3.2307692308);
const float Weights[3] = float[](0.2270270270, 0.3162162162, 0.0702702703);

vec3 Blur(vec2 coordinates)
{
    // The taps spread twice as wide as the pixels: a quarter picture blurred this way is soft on the whole screen.
    const vec2 step = uniDirection * uniInverseSize * 2.0;
    vec3 sum = texture(uniBlurred, coordinates).rgb * Weights[0];
    for (int i = 1; i < 3; ++i)
    {
        sum += texture(uniBlurred, coordinates + step * Offsets[i]).rgb * Weights[i];
        sum += texture(uniBlurred, coordinates - step * Offsets[i]).rgb * Weights[i];
    }
    return sum;
}

void main()
{
    const vec2 coordinates = gl_FragCoord.xy * uniInverseSize;
    if (uniMode == BlurMode)
    {
        outColor = vec4(Blur(coordinates), 1.0);
        return;
    }

    const vec3 sharp = texture(uniFrame, coordinates).rgb;
    const vec3 blurred = texture(uniBlurred, coordinates).rgb;

    // Paler: towards its own grey (the brightness of the color as the eye sees it, Rec. 709 weights).
    const float grey = dot(blurred, vec3(0.2126, 0.7152, 0.0722));
    vec3 color = mix(blurred, vec3(grey), Paleness) * Brightness;

    // The vignette: the distance from the middle of the screen, the width made as long as the height (a circle, not an
    // oval), 1 at the corners of a 16:9 screen.
    const vec2 aspect = vec2(uniInverseSize.y / uniInverseSize.x, 1.0);
    const vec2 fromMiddle = (coordinates - 0.5) * aspect;
    const float corner = length(0.5 * aspect);
    const float vignette = smoothstep(VignetteStart, 1.0, length(fromMiddle) / corner);
    color *= 1.0 - VignetteStrength * vignette;

    outColor = vec4(mix(sharp, color, uniDarkening), 1.0);
}
