#version 460 core

// The color of the sky in the direction a pixel is seen in (see Sky.vert): a gradient from the haze of the horizon to the
// top, the sun, and over them the volumetric clouds, read from their map (see Renderer::Clouds and Clouds.comp).

layout(location = 0) in vec3 WorldDirection;

// The map of the clouds: rgb the light they send towards the eyes, a how much of the sky behind them shows through.
// u is the angle around, v the square root of the height above the horizon (see Renderer::Clouds). Read only when
// uniHasClouds: until the noise of the clouds is made the sky is clear.
layout(binding = 0) uniform sampler2D uniCloudMap;
layout(location = 4) uniform bool uniHasClouds;

// The sun of the level (see Renderer::Sun): the direction towards it in the world, and its light.
layout(location = 5) uniform vec3 uniSunDirection;
layout(location = 6) uniform vec3 uniSunColor;

// The haze of the horizon: the color of the fog of the level (linear), so the sky and the fogged walls far away meet
// without a seam. And the color of the top of the sky (linear, see Renderer::SkyTopColorSRGB).
layout(location = 7) uniform vec3 uniHorizonColor;
layout(location = 8) uniform vec3 uniTopColor;

layout(location = 0) out vec4 FragColor;

const float Pi = 3.14159265;

// The sun: a wide glow and a small bright core, as a power of how close the direction is to the sun (the cosine of the
// angle between them, 1 at the sun): the higher the power, the smaller the spot. The parts are times the light of the
// sun; the clouds hide it as much as they hide the sky behind them.
const float GlowPower = 24.0;
const float GlowStrength = 0.25;
const float CorePower = 400.0;
const float CoreStrength = 1.0;

// A smooth read of the map of the clouds (a cubic B-spline over 4 x 4 texels, with 4 linear reads, as SampleFogVolume
// of Lit.frag). Every texel of the map is a walk through the clouds that began at its own place of the first step, so
// neighbouring texels differ a little (grain); read linearly, the edges of the clouds, where the walks differ most,
// shimmered with it. The B-spline averages the texels around, a texel is a third of a degree: the forms stay.
vec4 SampleClouds(vec2 uv)
{
    vec2 size = vec2(textureSize(uniCloudMap, 0));
    vec2 coordinates = uv * size - 0.5;
    vec2 base = floor(coordinates);
    vec2 f = coordinates - base;

    vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0;
    vec2 w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
    vec2 w3 = f * f * f / 6.0;
    vec2 w2 = 1.0 - w0 - w1 - w3;

    vec2 g0 = w0 + w1;
    vec2 g1 = w2 + w3;
    vec2 low = (base - 0.5 + w1 / g0) / size;
    vec2 high = (base + 1.5 + w3 / g1) / size;

    // Level 0 by hand: the angle around jumps from 1 to 0 behind the eyes, and its derivatives there would pick a blur.
    return g0.y * (g0.x * textureLod(uniCloudMap, vec2(low.x, low.y), 0.0) +
                   g1.x * textureLod(uniCloudMap, vec2(high.x, low.y), 0.0)) +
           g1.y * (g0.x * textureLod(uniCloudMap, vec2(low.x, high.y), 0.0) +
                   g1.x * textureLod(uniCloudMap, vec2(high.x, high.y), 0.0));
}

void main()
{
    vec3 direction = normalize(WorldDirection);

    // The gradient: 0 at the horizon, 1 straight up (below the horizon, the horizon color).
    float height = max(direction.y, 0.0);
    vec3 sky = mix(uniHorizonColor, uniTopColor, sqrt(height));

    float closeness = max(dot(direction, uniSunDirection), 0.0);
    sky += uniSunColor * (GlowStrength * pow(closeness, GlowPower) + CoreStrength * pow(closeness, CorePower));

    vec3 color = sky;
    if (uniHasClouds && direction.y > 0.0)
    {
        // The texel of the direction: the angle around the vertical (atan of z and x, -Pi..Pi, the map repeats around)
        // and the angle above the horizon (asin of the height, 0..Pi / 2), both made 0..1.
        vec2 uv = vec2(atan(direction.z, direction.x) / (2.0 * Pi), sqrt(asin(min(direction.y, 1.0)) / (0.5 * Pi)));
        vec4 clouds = SampleClouds(uv);

        // The sky shows through as much as the clouds let it, and the light of the clouds comes over it.
        color = sky * clouds.a + clouds.rgb;
    }

    FragColor = vec4(color, 1.0);
}
