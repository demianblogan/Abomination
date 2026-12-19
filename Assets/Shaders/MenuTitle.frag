#version 460 core

// The title of the main menu over the scene (see Renderer::MenuTitleRenderer): the letters of the game's name in tarnished
// bronze (a picture, Tools/Blender/MakeMainTitle.py), a gleam passing over them every few seconds, with a dark outline,
// over a band of dark smoke that slowly rolls and drifts, embers rising through it and a faint flickering glow of fire
// behind the letters, so they stand out from the bright foggy sky. The smoke and the embers are made here from noise,
// the outline and the glow are read from soft masks made beforehand; all in the sRGB values of the screen, like the game
// interface.
//
// Measures are written for a screen 1080 pixels high and scaled by uniScale (its height / 1080).

layout(location = 0) uniform vec2 uniScreenSize;
layout(location = 1) uniform vec4 uniTitleRect;
layout(location = 2) uniform float uniTime;
layout(location = 3) uniform float uniScale;
// How much of the title is seen: the pages of options fade it out (see UI::MainMenu::GetTitleOpacity).
layout(location = 4) uniform float uniOpacity;
layout(binding = 0) uniform sampler2D uniTitle;

// The soft masks of the title (Tools/Blender/MakeMainTitleGlow.py): red the outline, green the glow of fire.
layout(binding = 1) uniform sampler2D uniTitleMasks;

layout(location = 0) in vec2 inPixel;
layout(location = 0) out vec4 outColor;

// --- Noise -----------------------------------------------------------------------------------------------------------

// A random number 0..1 for a cell of a grid (p: whole numbers). Integer arithmetic (the PCG hash mixed over both
// coordinates): the usual fract(sin(...)) loses its randomness on video cards whose sin is not precise for large
// numbers, and the noise turns into visible squares.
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

// Fractal noise: five octaves, each twice as fine and half as strong: the soft billows of smoke.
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

// --- The title -------------------------------------------------------------------------------------------------------

// Where a pixel of the screen is in the picture of the title, 0..1 (outside it beyond). The texture's rows go up
// (OpenGL), the pixels of the screen go down.
vec2 TitleUV(vec2 pixel)
{
    vec2 uv = (pixel - uniTitleRect.xy) / uniTitleRect.zw;
    return vec2(uv.x, 1.0 - uv.y);
}

bool IsInPicture(vec2 uv)
{
    return all(greaterThanEqual(uv, vec2(0.0))) && all(lessThanEqual(uv, vec2(1.0)));
}

// --- The band of smoke -----------------------------------------------------------------------------------------------

// How much of the band a point is in (position in 1080p units from the middle of the letters): an ellipse round the
// title, 760 x 175 across its half axes, with ragged edges that drift.
float Band(vec2 point, float roughness)
{
    float edge = Fbm(point / 140.0 + vec2(uniTime * 0.05, -uniTime * 0.03)) * roughness;
    return smoothstep(1.0, 0.45, length(point / vec2(760.0, 175.0)) + edge - roughness * 0.5);
}

// The density of the smoke: fractal noise warped by another one (domain warping), so its billows roll and curl as they
// drift instead of only sliding.
float Smoke(vec2 point)
{
    vec2 p = point / 260.0;
    vec2 drift = vec2(uniTime * 0.04, -uniTime * 0.025);
    float warp = Fbm(p + drift);
    return Fbm(p * 1.3 + vec2(warp * 1.6) - drift * 1.5);
}

// Embers rising through the smoke: three layers of a grid of cells moving up, some cells with a spark in them that sways
// and flickers and fades out over its life. Returns the light they add.
vec3 Embers(vec2 point)
{
    vec3 light = vec3(0.0);
    for (int layer = 0; layer < 3; ++layer)
    {
        float cellSize = 60.0 + float(layer) * 40.0;
        float speed = 28.0 + float(layer) * 14.0;
        vec2 p = point + vec2(0.0, uniTime * speed);
        vec2 cell = floor(p / cellSize);
        float random = Hash(cell + vec2(float(layer) * 97.0, 0.0));
        // Half the cells have a spark.
        if (random > 0.5)
            continue;
        vec2 spark = (cell + vec2(0.2 + 0.6 * Hash(cell + vec2(0.0, 5003.0)), 0.5)) * cellSize;
        spark.x += sin(uniTime * (0.8 + random * 2.0) + random * 40.0) * 10.0;
        float distance = length(p - spark);
        float life = fract(random * 7.0 + uniTime * 0.12);
        float flicker = 0.6 + 0.4 * sin(uniTime * 9.0 + random * 50.0);
        // A small round spot of light, 1.5-2.5 pixels across, dimmer as it ages.
        light += exp(-distance * distance / (2.5 + float(layer))) * (1.0 - life) * flicker * vec3(1.0, 0.45, 0.12) * 2.5;
    }
    return light * smoothstep(-0.1, 0.6, Band(point, 0.7));
}

// --- The gleam -------------------------------------------------------------------------------------------------------

// How long a gleam takes to pass over the title and how often one passes, in seconds; how far it reaches beyond the ends
// of the title (1080p units from the middle, which the letters reach at about 530), and the slant and the half width of
// its band.
const float GleamPassTime = 2.4;
const float GleamPeriod = 7.0;
const float GleamReach = 760.0;
const float GleamSlant = 0.45;
const float GleamHalfWidth = 38.0;

// The light of the gleam at a point (1080p units from the middle of the letters): a slanted band of light that passes
// over the letters from left to right, then rests until the next pass. 0..1, strongest in the middle of the band.
float Gleam(vec2 point)
{
    float phase = mod(uniTime, GleamPeriod) / GleamPassTime;
    if (phase > 1.0)
        return 0.0;
    // Smoothstep: it starts and ends gently, faster in the middle of the title.
    float across = mix(-GleamReach, GleamReach, phase * phase * (3.0 - 2.0 * phase));
    // The band leans forward: its top is ahead of its foot (y grows down the screen).
    float distance = point.x - point.y * GleamSlant - across;
    return exp(-distance * distance / (GleamHalfWidth * GleamHalfWidth));
}

void main()
{
    // The pixel in 1080p units from the middle of the letters, so the noise has the same size on every screen.
    vec2 center = uniTitleRect.xy + uniTitleRect.zw * 0.5;
    vec2 point = (inPixel - center) / uniScale;

    // The smoke: always somewhat dark behind the letters, darker where it billows.
    float density = Band(point, 0.9) * (0.5 + 0.5 * smoothstep(0.2, 0.6, Smoke(point)));
    vec3 color = vec3(0.02, 0.025, 0.02);
    float alpha = density * 0.88;

    // The title and its masks at this pixel (nothing outside the picture).
    vec2 uv = TitleUV(inPixel);
    bool isInPicture = IsInPicture(uv);
    vec4 title = isInPicture ? texture(uniTitle, uv) : vec4(0.0);
    vec2 masks = isInPicture ? texture(uniTitleMasks, uv).rg : vec2(0.0);

    // The outline: the letters grown by about 8 pixels with a soft edge, nearly black.
    float outline = masks.r * 0.95;
    color = mix(color, vec3(0.0), outline);
    alpha = max(alpha, outline);

    // The letters over the smoke and the outline, and the gleam passing over them: brightest on the bright metal,
    // faint on the dark tarnish (by the brightness of the letters at the pixel), in the warm white of polished bronze.
    float brightness = dot(title.rgb, vec3(0.299, 0.587, 0.114));
    vec3 gleam = vec3(1.0, 0.9, 0.68) * Gleam(point) * (0.25 + 1.1 * brightness);
    color = mix(color, min(title.rgb + gleam, vec3(1.0)), title.a);
    alpha = max(alpha, title.a);

    // Light, added over all of it but the letters: the embers, and a faint glow of fire behind the letters that
    // flickers (two waves and a little noise), the letters blurred wide, in orange.
    float flicker = 0.75 + 0.15 * sin(uniTime * 7.3) + 0.1 * sin(uniTime * 13.1 + 1.7) +
                    0.1 * (Noise(vec2(uniTime * 6.0, 0.0)) - 0.5);
    float heat = masks.g;
    vec3 light = (Embers(point) + vec3(1.0, 0.42, 0.1) * heat * 0.6 * flicker) * (1.0 - title.a);

    // Premultiplied alpha (the renderer blends with ONE, ONE_MINUS_SRC_ALPHA): the smoke and the letters cover what lies
    // under them by alpha, and the light is added on top, also where nothing covers (the sky through thin smoke).
    // Fading premultiplied color is scaling all of it.
    outColor = vec4(color * alpha + light, alpha) * uniOpacity;
}
