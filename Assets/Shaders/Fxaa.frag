#version 460 core

// FXAA: smooths the stairs of the edges of the finished picture (see Renderer::SceneFramebuffer). Timothy Lottes,
// "FXAA 3.11" (NVIDIA, 2011), the "quality" variant, written out step by step after Simon Rodriguez, "Implementing FXAA"
// (2016). It needs nothing but the picture itself: where the brightness jumps, it finds which way the edge runs and how
// far along it the stair goes on, and reads the pixel a little across the edge, blending the two sides as much as the
// edge covers this pixel. Cheap (one pass, a few reads), but it only sees the screen: a stair thinner than a pixel that
// flickers as the camera moves (a far railing) stays.
//
// Present wrote the picture as it should be shown (sRGB numbers 0..1) with its brightness in alpha. The film grain comes
// here, after the smoothing: FXAA would take the grain for edges and smooth it away.

layout(binding = 0) uniform sampler2D uniPicture;

// 1 / the size of the picture in pixels (the screen).
layout(location = 0) uniform vec2 uniInverseSize;

// The film grain (see Present.frag): its strength (0 none) and the number of the frame.
layout(location = 1) uniform float uniGrainStrength;
layout(location = 2) uniform int uniFrame;

layout(location = 0) out vec4 FragColor;

// A difference of brightness is an edge only if it is at least this part of the brightest pixel around (1/8: edges in
// the dark are found as well as in the light) and at least this much at all (the darkest noise is no edge).
const float EdgeThreshold = 0.125;
const float EdgeThresholdMinimum = 0.0312;

// How much a pixel is blended with its neighbours when it differs from all of them (a lone bright texel, a thin line):
// 1 a lot (soft), 0 never. Low, so the pixels of the textures keep their hard edges.
const float SubpixelBlend = 0.5;

// The walk along an edge to its ends: so many steps, each that many pixels; the first ones short (most stairs are short),
// then longer, up to 8 pixels, so a long, flat stair is found in few reads.
const int SearchStepCount = 12;
const float SearchSteps[SearchStepCount] = float[](1.0, 1.0, 1.0, 1.0, 1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 4.0, 8.0);

// The brightness at a place of the picture (from alpha, where Present put it).
float ReadLuma(vec2 coordinates)
{
    return textureLod(uniPicture, coordinates, 0.0).a;
}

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

// The smoothed color of this pixel.
vec3 ApplyFxaa(vec2 coordinates)
{
    vec4 center = textureLod(uniPicture, coordinates, 0.0);
    float lumaCenter = center.a;

    // The four neighbours across and up; if they barely differ, there is no edge here (most of the screen): done.
    float lumaDown = textureLodOffset(uniPicture, coordinates, 0.0, ivec2(0, -1)).a;
    float lumaUp = textureLodOffset(uniPicture, coordinates, 0.0, ivec2(0, 1)).a;
    float lumaLeft = textureLodOffset(uniPicture, coordinates, 0.0, ivec2(-1, 0)).a;
    float lumaRight = textureLodOffset(uniPicture, coordinates, 0.0, ivec2(1, 0)).a;
    float lumaMinimum = min(lumaCenter, min(min(lumaDown, lumaUp), min(lumaLeft, lumaRight)));
    float lumaMaximum = max(lumaCenter, max(max(lumaDown, lumaUp), max(lumaLeft, lumaRight)));
    float lumaRange = lumaMaximum - lumaMinimum;
    if (lumaRange < max(EdgeThresholdMinimum, lumaMaximum * EdgeThreshold))
        return center.rgb;

    // The four corners, and which way the edge runs: across (horizontal) if the brightness changes more from row to row
    // than from column to column. Each row and column is weighed by how sharply it bends (second differences), the middle
    // ones twice.
    float lumaDownLeft = textureLodOffset(uniPicture, coordinates, 0.0, ivec2(-1, -1)).a;
    float lumaUpRight = textureLodOffset(uniPicture, coordinates, 0.0, ivec2(1, 1)).a;
    float lumaUpLeft = textureLodOffset(uniPicture, coordinates, 0.0, ivec2(-1, 1)).a;
    float lumaDownRight = textureLodOffset(uniPicture, coordinates, 0.0, ivec2(1, -1)).a;
    float lumaDownUp = lumaDown + lumaUp;
    float lumaLeftRight = lumaLeft + lumaRight;
    float lumaLeftCorners = lumaDownLeft + lumaUpLeft;
    float lumaDownCorners = lumaDownLeft + lumaDownRight;
    float lumaRightCorners = lumaDownRight + lumaUpRight;
    float lumaUpCorners = lumaUpRight + lumaUpLeft;
    float edgeHorizontal = abs(-2.0 * lumaLeft + lumaLeftCorners) + abs(-2.0 * lumaCenter + lumaDownUp) * 2.0 +
                           abs(-2.0 * lumaRight + lumaRightCorners);
    float edgeVertical = abs(-2.0 * lumaUp + lumaUpCorners) + abs(-2.0 * lumaCenter + lumaLeftRight) * 2.0 +
                         abs(-2.0 * lumaDown + lumaDownCorners);
    bool isHorizontal = edgeHorizontal >= edgeVertical;

    // Which side of this pixel the edge lies on: the neighbour across it that differs more. stepLength: one pixel
    // towards that side.
    float luma1 = isHorizontal ? lumaDown : lumaLeft;
    float luma2 = isHorizontal ? lumaUp : lumaRight;
    float gradient1 = luma1 - lumaCenter;
    float gradient2 = luma2 - lumaCenter;
    bool isSide1Steepest = abs(gradient1) >= abs(gradient2);
    float gradientScaled = 0.25 * max(abs(gradient1), abs(gradient2));
    float stepLength = isHorizontal ? uniInverseSize.y : uniInverseSize.x;
    float lumaLocalAverage;
    if (isSide1Steepest)
    {
        stepLength = -stepLength;
        lumaLocalAverage = 0.5 * (luma1 + lumaCenter);
    }
    else
        lumaLocalAverage = 0.5 * (luma2 + lumaCenter);

    // The walk starts on the edge itself, half a pixel towards it, and goes both ways along it until the brightness
    // there differs from the average of the two sides as much as the edge did: the ends of the stair.
    vec2 onEdge = coordinates;
    if (isHorizontal)
        onEdge.y += stepLength * 0.5;
    else
        onEdge.x += stepLength * 0.5;
    vec2 along = isHorizontal ? vec2(uniInverseSize.x, 0.0) : vec2(0.0, uniInverseSize.y);
    vec2 end1 = onEdge - along * SearchSteps[0];
    vec2 end2 = onEdge + along * SearchSteps[0];
    float lumaEnd1 = ReadLuma(end1) - lumaLocalAverage;
    float lumaEnd2 = ReadLuma(end2) - lumaLocalAverage;
    bool isEnd1Reached = abs(lumaEnd1) >= gradientScaled;
    bool isEnd2Reached = abs(lumaEnd2) >= gradientScaled;
    for (int step = 1; step < SearchStepCount && !(isEnd1Reached && isEnd2Reached); ++step)
    {
        if (!isEnd1Reached)
        {
            end1 -= along * SearchSteps[step];
            lumaEnd1 = ReadLuma(end1) - lumaLocalAverage;
            isEnd1Reached = abs(lumaEnd1) >= gradientScaled;
        }
        if (!isEnd2Reached)
        {
            end2 += along * SearchSteps[step];
            lumaEnd2 = ReadLuma(end2) - lumaLocalAverage;
            isEnd2Reached = abs(lumaEnd2) >= gradientScaled;
        }
    }

    // How far this pixel is from the nearer end, of the whole stair: at the end of a stair the pixel is blended most (half
    // a pixel across), in its middle not at all, so the stair becomes a straight slope.
    float distance1 = isHorizontal ? coordinates.x - end1.x : coordinates.y - end1.y;
    float distance2 = isHorizontal ? end2.x - coordinates.x : end2.y - coordinates.y;
    bool isEnd1Nearer = distance1 < distance2;
    float pixelOffset = -min(distance1, distance2) / (distance1 + distance2) + 0.5;

    // Only if the nearer end goes the right way: brighter there if this pixel is darker than the edge, and the other way
    // round. Otherwise this pixel is not on the stair's slope.
    bool isCenterDarker = lumaCenter < lumaLocalAverage;
    bool isRightWay = ((isEnd1Nearer ? lumaEnd1 : lumaEnd2) < 0.0) != isCenterDarker;
    float offset = isRightWay ? pixelOffset : 0.0;

    // A pixel that differs from all its neighbours (a thin line, a lone point) is blended by how much it differs from
    // their average, smoothly, at most SubpixelBlend.
    float lumaAverage = (2.0 * (lumaDownUp + lumaLeftRight) + lumaLeftCorners + lumaRightCorners) / 12.0;
    float subpixel = clamp(abs(lumaAverage - lumaCenter) / lumaRange, 0.0, 1.0);
    subpixel = (-2.0 * subpixel + 3.0) * subpixel * subpixel;
    offset = max(offset, subpixel * subpixel * SubpixelBlend);

    // The color read that far across the edge: the smooth reading of the texture blends the two sides.
    vec2 blended = coordinates;
    if (isHorizontal)
        blended.y += offset * stepLength;
    else
        blended.x += offset * stepLength;
    return textureLod(uniPicture, blended, 0.0).rgb;
}

void main()
{
    vec2 coordinates = gl_FragCoord.xy * uniInverseSize;
    vec3 color = ApplyFxaa(coordinates);

    // The film grain, as Present.frag adds it without FXAA (see there).
    if (uniGrainStrength > 0.0)
    {
        float brightness = dot(color, vec3(0.2126, 0.7152, 0.0722));
        float amount = uniGrainStrength * (0.4 + 2.4 * brightness * (1.0 - brightness));
        color += (CalculateGrainNoise(uvec2(gl_FragCoord.xy), uint(uniFrame)) - 0.5) * 2.0 * amount;
    }

    FragColor = vec4(color, 1.0);
}
