#version 460 core

// A patch of fog behind an item of a menu under the mouse (see Renderer::MenuFogRenderer): pale grey-green mist, thick
// in the middle of the item and thinning out softly round it, slowly billowing and drifting sideways. Made from noise,
// in the sRGB values of the screen, like the game interface.

layout(location = 0) uniform vec2 uniScreenSize;
layout(location = 1) uniform vec4 uniRect;
layout(location = 2) uniform float uniTime;
layout(location = 3) uniform float uniScale;
layout(location = 4) uniform float uniStrength;
layout(location = 5) uniform float uniSeed;

layout(location = 0) in vec2 inPixel;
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

// Fractal noise: four octaves, each twice as fine and half as strong.
float Fbm(vec2 p)
{
    float value = 0.0;
    float amplitude = 0.5;
    for (int octave = 0; octave < 4; ++octave)
    {
        value += amplitude * Noise(p);
        p = p * 2.03 + 17.0;
        amplitude *= 0.5;
    }
    return value;
}

void main()
{
    // The pixel in 1080p units from the middle of the item, so the fog is the same size on every screen.
    vec2 center = uniRect.xy + uniRect.zw * 0.5;
    vec2 point = (inPixel - center) / uniScale;
    vec2 halfSize = uniRect.zw * 0.5 / uniScale;

    // An ellipse a little wider than the text and twice as tall as the item, fading out to its edge.
    float distance = length(point / (halfSize * vec2(1.15, 2.6)));
    float shape = smoothstep(1.0, 0.25, distance);

    // Billows that roll (the noise warped by another) and drift to the right; the seed moves each item's fog elsewhere
    // in the noise.
    vec2 p = point / 70.0 + vec2(uniSeed, uniSeed * 0.37);
    vec2 drift = vec2(uniTime * 0.25, uniTime * 0.04);
    float warp = Fbm(p - drift * 0.5);
    float billows = Fbm(p * 1.4 + vec2(warp * 1.3) - drift);
    float density = shape * smoothstep(0.25, 0.75, billows);

    outColor = vec4(0.62, 0.68, 0.62, density * 0.55 * uniStrength);
}
