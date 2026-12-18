#version 460 core

// The fill of the loading groove (see Renderer::LoadingFillRenderer): thick dark blood running along the groove up to
// how far the level has loaded. It is round like a cylinder lying in the groove (lighter along its middle), slow waves
// go through it, a glossy highlight runs along its upper side, and its front swells into a light meniscus. Made from
// noise, in the sRGB values of the screen, like the game interface.

layout(location = 0) uniform vec2 uniScreenSize;
layout(location = 1) uniform vec4 uniRect;
layout(location = 2) uniform float uniTime;
layout(location = 3) uniform float uniProgress;
layout(location = 4) uniform float uniOpacity;

layout(location = 0) in vec2 inSlot;
layout(location = 0) out vec4 outColor;

// A random number 0..1 for a cell of a grid (p: whole numbers). Integer arithmetic, the PCG hash: fract(sin(...)) is
// not precise enough on some video cards and shows squares (see MenuTitle.frag).
float Hash(vec2 p)
{
    uvec2 v = uvec2(ivec2(p) + 32768);
    uint h = v.x * 747796405u + v.y * 2891336453u;
    h = ((h >> ((h >> 28u) + 4u)) ^ h) * 277803737u;
    h = (h >> 22u) ^ h;
    return float(h) / 4294967295.0;
}

// Value noise: random values at the corners of a grid, blended smoothly between them.
float Noise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(Hash(cell), Hash(cell + vec2(1.0, 0.0)), u.x),
               mix(Hash(cell + vec2(0.0, 1.0)), Hash(cell + vec2(1.0, 1.0)), u.x), u.y);
}

// Fractal noise: five octaves, each twice as fine and half as strong.
float Fbm(vec2 p)
{
    float value = 0.0;
    float amplitude = 0.5;
    for (int octave = 0; octave < 5; ++octave)
    {
        value += amplitude * Noise(p);
        p = p * 2.03 + 17.0;
        amplitude *= 0.5;
    }
    return value;
}

void main()
{
    // Nothing past the front: the groove is still empty there.
    if (inSlot.x > uniProgress)
        discard;

    // The point in heights of the slot: x runs along its whole length (about 20 heights), y across it, 0..1.
    float slotLength = uniRect.z / uniRect.w;
    vec2 point = vec2(inSlot.x * slotLength, inSlot.y);
    // How far behind the front, in heights of the slot.
    float behind = (uniProgress - inSlot.x) * slotLength;

    // Across the groove -1..1, and the blood as a cylinder: sqrt(1 - x²) is 1 along its middle, 0 at the walls.
    float across = inSlot.y * 2.0 - 1.0;
    float roundness = sqrt(max(1.0 - across * across, 0.0));

    // Slow waves: noise drifting along the groove, a little across.
    float waves = Fbm(vec2(point.x * 0.9 - uniTime * 0.5, point.y * 2.0 + uniTime * 0.15));
    vec3 deep = vec3(0.18, 0.0, 0.01);
    vec3 lit = vec3(0.75, 0.03, 0.05);
    vec3 color = mix(deep, lit, roundness * (0.55 + 0.45 * waves));

    // The gloss: a band along the upper side (0.35..0.95 of the height), brighter and dimmer as the waves pass under it;
    // the cube makes it a narrow, wet highlight.
    float upperSide = smoothstep(0.35, 0.75, inSlot.y) * smoothstep(0.95, 0.8, inSlot.y);
    float gloss = pow(upperSide * (0.6 + 0.4 * sin(point.x * 1.7 - uniTime * 1.4 + waves * 4.0)), 3.0);
    color += vec3(1.0, 0.55, 0.5) * gloss * 0.9;

    // The meniscus: the front swells and catches light, fading out within half a height behind it.
    float meniscus = exp(-behind * 2.5);
    color += vec3(0.9, 0.15, 0.12) * meniscus * roundness * 0.8;

    outColor = vec4(color, uniOpacity);
}
