#version 460 core

// The ring of the weapon wheel (see Renderer::WeaponWheelRenderer), drawn as pixel art: the screen is cut into squares of
// uniPixelSize pixels, and every square gets one color, so the ring has the coarse pixels of the icons. Rusty iron, dark
// at the inner edge and rust at the outer one, rough and scratched; dark lines between the segments, a bright rim
// outside. The chosen segment slides out and glows like an ember; a weapon with no ammunition is grey; an empty segment
// is darker.

layout(location = 1) uniform vec2 uniCenter;
layout(location = 2) uniform vec2 uniRadii;
layout(location = 3) uniform float uniPixelSize;
layout(location = 4) uniform float uniOpenness;
layout(location = 5) uniform int uniHeldSegment;
layout(location = 6) uniform vec2 uniPointer;
layout(location = 7) uniform vec4 uniSegments[8];

layout(location = 0) in vec2 inPixel;
layout(location = 0) out vec4 FragColor;

const int SegmentCount = 8;
const float Pi = 3.14159265;
const float SegmentAngle = 2.0 * Pi / float(SegmentCount);

// How far the chosen segment slides out, and how wide its glow is (pixels of the art).
const float SlideDistance = 7.0;
const float GlowWidth = 5.0;

// The colors of a segment from its inner edge to its outer one, and of its rim: locked, ready, empty, and the chosen one.
const vec3 InnerColors[3] = vec3[3](vec3(0.078, 0.063, 0.047), vec3(0.078, 0.063, 0.047), vec3(0.086, 0.086, 0.086));
const vec3 OuterColors[3] = vec3[3](vec3(0.141, 0.086, 0.055), vec3(0.353, 0.204, 0.125), vec3(0.298, 0.298, 0.290));
const vec3 RimColors[3] = vec3[3](vec3(0.290, 0.188, 0.125), vec3(0.541, 0.329, 0.196), vec3(0.439, 0.439, 0.439));
const vec3 ChosenInner = vec3(0.165, 0.071, 0.024);
const vec3 ChosenOuter = vec3(0.690, 0.345, 0.118);
const vec3 ChosenRim = vec3(0.941, 0.627, 0.282);
const vec3 Line = vec3(0.039, 0.031, 0.024);
const vec3 HeldBorder = vec3(0.784, 0.604, 0.384);

// The shadow under the ring: its color and how dark it is at its darkest.
const vec3 ShadowColor = vec3(0.020, 0.016, 0.012);
const float ShadowStrength = 0.8;

// A number 0..1 for a square of the art, always the same for the same square.
float Hash(vec2 square)
{
    return fract(sin(dot(square, vec2(127.1, 311.7))) * 43758.5453);
}

// Smooth noise over the squares of the art, three sizes of blots added up: the rough surface of the iron.
float Noise(vec2 position)
{
    vec2 cell = floor(position);
    vec2 t = fract(position);
    t = t * t * (3.0 - 2.0 * t);
    return mix(mix(Hash(cell), Hash(cell + vec2(1.0, 0.0)), t.x), mix(Hash(cell + vec2(0.0, 1.0)), Hash(cell + vec2(1.0)), t.x),
               t.y);
}
float Rough(vec2 square)
{
    return 0.55 * Noise(square / 8.0) + 0.3 * Noise(square / 4.0 + 17.0) + 0.15 * Noise(square / 2.0 + 41.0);
}

// The angle of a direction clockwise from the top of the screen (y down), 0..2 pi.
float AngleFromTop(vec2 direction)
{
    float angle = atan(direction.x, -direction.y);
    return angle < 0.0 ? angle + 2.0 * Pi : angle;
}

// The difference of two angles, -pi..pi.
float AngleDifference(float a, float b)
{
    float difference = a - b;
    return difference - 2.0 * Pi * floor((difference + Pi) / (2.0 * Pi));
}

void main()
{
    // The square of the art this pixel is in, relative to the middle of the wheel, and its middle in squares. The ring
    // grows from 85% as it opens.
    float scale = mix(0.85, 1.0, uniOpenness);
    vec2 square = floor((inPixel - uniCenter) / (uniPixelSize * scale));
    vec2 position = square + 0.5;
    float outer = uniRadii.x / uniPixelSize;
    float inner = uniRadii.y / uniPixelSize;

    // The segment this square is in: by its angle; the chosen one is moved out, so its pixels are found with the
    // offset taken away.
    int segment = int(AngleFromTop(position) / SegmentAngle + 0.5) % SegmentCount;
    vec4 data = uniSegments[segment];
    float centerAngle = float(segment) * SegmentAngle;
    vec2 direction = vec2(sin(centerAngle), -cos(centerAngle));
    vec2 local = position - direction * SlideDistance * data.y;
    float radius = length(local);
    float side = (SegmentAngle * 0.5 - abs(AngleDifference(AngleFromTop(local), centerAngle))) * radius;

    vec4 color = vec4(0.0);
    int look = int(data.x + 0.5);
    float lift = data.y;
    if (side > 0.0 && radius >= inner && radius <= outer)
    {
        // The gradient from the inner edge to the outer one, broken by the rough surface, in six steps.
        float t = (radius - inner) / (outer - inner);
        float shade = clamp(floor((t * 0.85 + (Rough(square + float(segment) * 37.0) - 0.5) * 0.35) * 6.0 + 0.5) / 6.0,
                            0.0, 1.0);
        vec3 innerColor = mix(InnerColors[look], ChosenInner, lift * float(look == 1));
        vec3 outerColor = mix(OuterColors[look], ChosenOuter, lift * float(look == 1));
        vec3 rimColor = mix(RimColors[look], ChosenRim, lift * float(look == 1));
        vec3 rgb = mix(innerColor, outerColor, shade);
        if (Hash(square + 91.0) < 0.05)
            rgb = mix(rgb, rimColor, 0.35);
        float alpha = look == 0 ? 0.88 : 0.93;

        // The edges: dark lines between the segments and inside, the bright rim outside, the border of the weapon in the
        // hands.
        if (side < 1.6)
        {
            rgb = Line;
            alpha = 0.95;
        }
        else if (radius > outer - 2.0)
        {
            rgb = rimColor;
            alpha = 0.95;
        }
        else if (radius < inner + 1.5)
        {
            rgb = Line;
            alpha = 0.95;
        }
        else if (segment == uniHeldSegment && (radius < inner + 3.5 || side < 3.6))
            rgb = mix(rgb, HeldBorder, 0.7);
        color = vec4(rgb, alpha * data.z);
    }
    else if (look == 1 && lift > 0.0 && side > 0.0 && radius > outer && radius < outer + GlowWidth)
    {
        // The glow of the chosen segment beyond its rim, fading out in three steps.
        float glow = floor((1.0 - (radius - outer) / GlowWidth) * 3.0 + 0.5) / 3.0;
        color = vec4(0.941, 0.541, 0.188, 0.5 * glow * lift * data.z);
    }

    // The pointer: a small ember wedge just inside the inner edge, in the direction the mouse points.
    if (uniPointer.y > 0.5)
    {
        float pointerRadius = length(position);
        float across = abs(AngleDifference(AngleFromTop(position), uniPointer.x));
        float depth = (pointerRadius - (inner - 12.0)) / 8.0;
        if (depth > 0.0 && depth < 1.0 && across < 0.16 * (1.0 - depth))
            color = vec4(ChosenRim, 1.0);
    }

    // Under it all, a smooth shadow: darkest a little inside the inner edge, fading out past the outer one. It fills the
    // gap a segment leaves as it slides out, and calms the contrast between the coarse pixels of the ring and the soft
    // blurred picture behind it. Smooth, not in squares: it belongs to the picture behind, not to the pixel art.
    float smoothRadius = length(inPixel - uniCenter) / (uniPixelSize * scale);
    float shadow = smoothstep(inner * 0.55, inner, smoothRadius) *
                   (1.0 - smoothstep(inner, outer + 14.0, smoothRadius) * 0.9) *
                   (1.0 - smoothstep(outer, outer + 14.0, smoothRadius));
    vec4 under = vec4(ShadowColor, ShadowStrength * shadow);

    // The ring over the shadow (both with straight alpha).
    float alpha = color.a + under.a * (1.0 - color.a);
    vec3 rgb = alpha > 0.0 ? (color.rgb * color.a + under.rgb * under.a * (1.0 - color.a)) / alpha : vec3(0.0);
    alpha *= uniOpenness;
    if (alpha <= 0.0)
        discard;
    FragColor = vec4(rgb, alpha);
}
