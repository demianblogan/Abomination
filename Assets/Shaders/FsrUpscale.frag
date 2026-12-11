#version 460 core

// FSR 1 upscaling, its first pass: EASU, "edge adaptive spatial upsampling" (AMD FidelityFX Super Resolution 1.0, 2021,
// MIT license; written out here after ffx_fsr1.h). The scene is drawn smaller than the screen (see
// Renderer::RenderSettings::renderScale), and this pass draws the screen out of it. A plain smooth stretch (bilinear)
// blends the 4 nearest texels by distance alone, and every edge goes soft and stair-shaped at once. EASU looks at 12
// texels around, finds which way an edge runs through them and how sharp it is, and reads them through a Lanczos-like
// filter stretched along the edge: across the edge it stays sharp, along it smooth. Then FsrSharpen.frag (RCAS) gives
// back the last of the sharpness.
//
// The 12 texels, f the one whose middle is nearest below and left of this pixel, the point read inside the square of
// f, g, j and k:
//
//       b c
//     e f g h
//     i j k l
//       n o
//
// The picture is the finished one (sRGB numbers 0..1, see SceneFramebuffer): EASU is made for what the eye sees, not for
// linear light.

layout(binding = 0) uniform sampler2D uniPicture;

// The size of the picture / the size of the screen (below 1 when the scene is smaller, the render scale).
layout(location = 0) uniform vec2 uniScale;

layout(location = 0) out vec4 FragColor;

// The texel at the offset from f, the edges of the picture repeated beyond it.
vec3 ReadTexel(ivec2 f, ivec2 offset, ivec2 size)
{
    return texelFetch(uniPicture, clamp(f + offset, ivec2(0), size - 1), 0).rgb;
}

// A brightness cheap to compute, enough to find edges: green counts double (the eye sees it brightest).
float CalculateLuma(vec3 color)
{
    return color.b * 0.5 + (color.r * 0.5 + color.g);
}

// Adds what one of the 4 inner texels (f, g, j, k) says about the edge, weighed by how near the point read is to it.
// Around it, in a plus: a above, b left, c itself, d right, e below. The direction of the edge across is the difference
// of brightness from left to right (and top to bottom); how sharp it is: that difference against the larger of the two
// single steps. A clean edge (one big step) gives 1; a thin line (a step up and a step down, which cancel) gives 0.
void AddEdge(inout vec2 direction, inout float edge, float weight, float a, float b, float c, float d, float e)
{
    float differenceX = d - b;
    float stepX = max(abs(d - c), abs(c - b));
    float edgeX = clamp(abs(differenceX) / max(stepX, 1e-5), 0.0, 1.0);
    direction.x += differenceX * weight;
    edge += edgeX * edgeX * weight;

    float differenceY = e - a;
    float stepY = max(abs(e - c), abs(c - a));
    float edgeY = clamp(abs(differenceY) / max(stepY, 1e-5), 0.0, 1.0);
    direction.y += differenceY * weight;
    edge += edgeY * edgeY * weight;
}

// Adds one texel through the filter. offset is from the point read to the middle of the texel (texels); it is turned
// so x runs across the edge and y along it, and scaled by the shape of the filter (stretch), so the filter reaches
// further along the edge than across it. The filter: Lanczos 2 (a sinc that dips below 0 past the first texel, which
// keeps edges sharp), approximated without sin and sqrt: (25/16 (2/5 x² - 1)² - 9/16) times the window (lobe x² - 1)²,
// cut off where the window ends (clip).
void AddTap(inout vec3 sum, inout float weightSum, vec2 offset, vec2 direction, vec2 stretch, float lobe, float clip,
            vec3 color)
{
    vec2 turned = vec2(offset.x * direction.x + offset.y * direction.y, -offset.x * direction.y + offset.y * direction.x);
    turned *= stretch;
    float distanceSquared = min(dot(turned, turned), clip);
    float base = 2.0 / 5.0 * distanceSquared - 1.0;
    float window = lobe * distanceSquared - 1.0;
    base *= base;
    window *= window;
    base = 25.0 / 16.0 * base - (25.0 / 16.0 - 1.0);
    float weight = base * window;
    sum += color * weight;
    weightSum += weight;
}

void main()
{
    ivec2 size = textureSize(uniPicture, 0);

    // Where the middle of this pixel of the screen lies on the picture, in texels whose middles are whole numbers; f is
    // the texel below and left of it, and fraction how far the point is from f towards k (0..1 along x and y).
    vec2 position = gl_FragCoord.xy * uniScale - 0.5;
    vec2 floored = floor(position);
    vec2 fraction = position - floored;
    ivec2 f = ivec2(floored);

    vec3 bColor = ReadTexel(f, ivec2(0, -1), size);
    vec3 cColor = ReadTexel(f, ivec2(1, -1), size);
    vec3 eColor = ReadTexel(f, ivec2(-1, 0), size);
    vec3 fColor = ReadTexel(f, ivec2(0, 0), size);
    vec3 gColor = ReadTexel(f, ivec2(1, 0), size);
    vec3 hColor = ReadTexel(f, ivec2(2, 0), size);
    vec3 iColor = ReadTexel(f, ivec2(-1, 1), size);
    vec3 jColor = ReadTexel(f, ivec2(0, 1), size);
    vec3 kColor = ReadTexel(f, ivec2(1, 1), size);
    vec3 lColor = ReadTexel(f, ivec2(2, 1), size);
    vec3 nColor = ReadTexel(f, ivec2(0, 2), size);
    vec3 oColor = ReadTexel(f, ivec2(1, 2), size);

    float b = CalculateLuma(bColor), c = CalculateLuma(cColor), e = CalculateLuma(eColor), fL = CalculateLuma(fColor);
    float g = CalculateLuma(gColor), h = CalculateLuma(hColor), i = CalculateLuma(iColor), j = CalculateLuma(jColor);
    float k = CalculateLuma(kColor), l = CalculateLuma(lColor), n = CalculateLuma(nColor), o = CalculateLuma(oColor);

    // The edge around the point: what f, g, j and k say, each weighed as in a bilinear blend (the nearer, the more).
    vec2 direction = vec2(0.0);
    float edge = 0.0;
    AddEdge(direction, edge, (1.0 - fraction.x) * (1.0 - fraction.y), b, e, fL, g, j);
    AddEdge(direction, edge, fraction.x * (1.0 - fraction.y), c, fL, g, h, k);
    AddEdge(direction, edge, (1.0 - fraction.x) * fraction.y, fL, i, j, k, n);
    AddEdge(direction, edge, fraction.x * fraction.y, g, j, k, l, o);

    // The direction made 1 long (none found: along x, it does not matter then).
    float lengthSquared = dot(direction, direction);
    direction = lengthSquared < 1.0 / 32768.0 ? vec2(1.0, 0.0) : direction * inversesqrt(lengthSquared);

    // How much of an edge, 0..1 (from 0..2: x and y added), squared for a softer start.
    edge *= 0.5;
    edge *= edge;

    // The shape of the filter: on an edge it is squeezed across (x up to the diagonal's sqrt 2, the corners of a square
    // being further than its sides) and stretched along (y to half, which reaches twice as far).
    float diagonal = dot(direction, direction) / max(abs(direction.x), abs(direction.y));
    vec2 stretch = vec2(1.0 + (diagonal - 1.0) * edge, 1.0 - 0.5 * edge);

    // The window of the filter: from sqrt 2 texels with no edge to a little beyond 2 on an edge, and nothing beyond it.
    float lobe = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * edge;
    float clip = 1.0 / lobe;

    vec3 sum = vec3(0.0);
    float weightSum = 0.0;
    AddTap(sum, weightSum, vec2(0.0, -1.0) - fraction, direction, stretch, lobe, clip, bColor);
    AddTap(sum, weightSum, vec2(1.0, -1.0) - fraction, direction, stretch, lobe, clip, cColor);
    AddTap(sum, weightSum, vec2(-1.0, 1.0) - fraction, direction, stretch, lobe, clip, iColor);
    AddTap(sum, weightSum, vec2(0.0, 1.0) - fraction, direction, stretch, lobe, clip, jColor);
    AddTap(sum, weightSum, vec2(0.0, 0.0) - fraction, direction, stretch, lobe, clip, fColor);
    AddTap(sum, weightSum, vec2(-1.0, 0.0) - fraction, direction, stretch, lobe, clip, eColor);
    AddTap(sum, weightSum, vec2(1.0, 1.0) - fraction, direction, stretch, lobe, clip, kColor);
    AddTap(sum, weightSum, vec2(2.0, 1.0) - fraction, direction, stretch, lobe, clip, lColor);
    AddTap(sum, weightSum, vec2(2.0, 0.0) - fraction, direction, stretch, lobe, clip, hColor);
    AddTap(sum, weightSum, vec2(1.0, 0.0) - fraction, direction, stretch, lobe, clip, gColor);
    AddTap(sum, weightSum, vec2(1.0, 2.0) - fraction, direction, stretch, lobe, clip, oColor);
    AddTap(sum, weightSum, vec2(0.0, 2.0) - fraction, direction, stretch, lobe, clip, nColor);

    // The negative lobes of the filter can overshoot (a dark ring beside a bright edge): the result is kept within the
    // colors of the 4 nearest texels.
    vec3 lowest = min(min(fColor, gColor), min(jColor, kColor));
    vec3 highest = max(max(fColor, gColor), max(jColor, kColor));
    FragColor = vec4(clamp(sum / weightSum, lowest, highest), 1.0);
}
