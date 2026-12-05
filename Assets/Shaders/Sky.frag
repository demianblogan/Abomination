#version 460 core

// The color of the sky in the direction a pixel is seen in (see Sky.vert): two layers of clouds drifting over each
// other, like the sky of Quake, over a gradient from the horizon to the top; near the horizon the clouds fade into the
// haze of the horizon, so the repeating of their textures is never seen.

layout(location = 0) in vec3 WorldDirection;

// The two layers (Assets/Sky/<sky>/CloudsBack.png and CloudsFront.png): a dense back layer, and a torn front layer whose
// alpha shows the back one through its holes.
layout(binding = 0) uniform sampler2D uniCloudsBack;
layout(binding = 1) uniform sampler2D uniCloudsFront;

// Seconds since the game started: the clouds drift with it.
layout(location = 4) uniform float uniTime;

// The sun of the level (see Renderer::Sun): the direction towards it in the world, and its light.
layout(location = 5) uniform vec3 uniSunDirection;
layout(location = 6) uniform vec3 uniSunColor;

// The haze of the horizon: the color of the fog of the level (linear), so the sky and the fogged walls far away meet
// without a seam.
layout(location = 7) uniform vec3 uniHorizonColor;

layout(location = 0) out vec4 FragColor;

// The top of the sky: sRGB, as picked, converted below (the scene is drawn in linear values, see Present.frag).
const vec3 TopColor = vec3(0.16, 0.19, 0.17);

// The clouds lie on a flattened dome: a direction is projected onto it by dividing its horizontal part by its height
// (plus DomeFlatness, so the horizon is not infinitely far). Overhead they are large, towards the horizon they shrink
// and crowd together, as real clouds seen at a slant do.
const float DomeFlatness = 0.15;

// How many repeats of a texture fit across the dome (more: smaller clouds) and how fast each layer drifts (repeats per
// second, along x and z): the front layer is closer, so it is smaller and quicker, and drifts another way.
const float BackScale = 0.25;
const float FrontScale = 0.35;
const vec2 BackDrift = vec2(0.01, 0.006);
const vec2 FrontDrift = vec2(0.025, 0.012);

// Below this height of the direction (its y; 1 is straight up) the clouds fade into the haze of the horizon.
const float HazeHeight = 0.35;

// The sun behind the clouds: a wide glow and a small bright core, as a power of how close the direction is to the sun
// (the cosine of the angle between them, 1 at the sun): the higher the power, the smaller the spot. The parts are times
// the light of the sun, and the thick front clouds dim it to ThickCloudsLeft of itself.
const float GlowPower = 24.0;
const float GlowStrength = 0.25;
const float CorePower = 400.0;
const float CoreStrength = 1.0;
const float ThickCloudsLeft = 0.4;

vec3 ConvertSRGBToLinear(vec3 color)
{
    vec3 straight = color / 12.92;
    vec3 curved = pow((color + 0.055) / 1.055, vec3(2.4));
    return mix(curved, straight, lessThanEqual(color, vec3(0.04045)));
}

void main()
{
    vec3 direction = normalize(WorldDirection);

    // The gradient: 0 at the horizon, 1 straight up (below the horizon, the horizon color).
    float height = max(direction.y, 0.0);
    vec3 color = mix(uniHorizonColor, ConvertSRGBToLinear(TopColor), sqrt(height));

    if (direction.y > 0.0)
    {
        // Where the direction meets the dome, then each layer at its scale and drift. The textures are sRGB textures,
        // read as linear values.
        vec2 onDome = direction.xz / (direction.y + DomeFlatness);
        vec3 back = texture(uniCloudsBack, onDome * BackScale + uniTime * BackDrift).rgb;
        vec4 front = texture(uniCloudsFront, onDome * FrontScale + uniTime * FrontDrift);
        vec3 clouds = mix(back, front.rgb, front.a);

        // Towards the horizon the clouds give way to the haze: smoothstep goes from 1 at the horizon to 0 at HazeHeight.
        color = mix(clouds, color, smoothstep(HazeHeight, 0.0, direction.y));

        // The sun shines through, less where the front layer is thick.
        float closeness = max(dot(direction, uniSunDirection), 0.0);
        float sun = GlowStrength * pow(closeness, GlowPower) + CoreStrength * pow(closeness, CorePower);
        color += uniSunColor * sun * mix(1.0, ThickCloudsLeft, front.a);
    }

    FragColor = vec4(color, 1.0);
}
