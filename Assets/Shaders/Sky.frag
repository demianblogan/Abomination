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
        vec4 clouds = texture(uniCloudMap, uv);

        // The sky shows through as much as the clouds let it, and the light of the clouds comes over it.
        color = sky * clouds.a + clouds.rgb;
    }

    FragColor = vec4(color, 1.0);
}
