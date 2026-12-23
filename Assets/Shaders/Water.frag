#version 460 core

// The surface of the water (see Renderer::WaterRenderer), drawn over a copy of the finished scene: the world, the bed under
// the water included, and the sky.
//
//   eye                          what a pixel of the water shows:
//     \     reflection             - the world reflected in the ripples (the reflection probes),
//      \   /                       - the bed seen through the water, shifted a little by the ripples (refraction) and
//  ~~~~~\_/~~~~~~~ water             lost in the murk the deeper the eye looks into the water (Beer-Lambert),
//        \                         - the glint of the sun,
//         \  refraction            mixed by Fresnel: straight down the water is clear, at a grazing angle a mirror.
//  _______\______ bed

layout(location = 0) in vec3 WorldPosition;
layout(location = 1) in float ViewDepth;

// The ripples: a tiling map of normals (x east, y north, z up, as colors 0..1), and the color of the murk.
layout(binding = 0) uniform sampler2D uniWaterNormals;
layout(binding = 1) uniform sampler2D uniWaterColor;

// The copy of the scene under the water: its colors (linear) and depths (0..1 of the depth buffer).
layout(binding = 2) uniform sampler2D uniSceneColor;
layout(binding = 3) uniform sampler2D uniSceneDepth;

// Seconds since the start, the ripples run with it.
layout(location = 2) uniform float uniTime;
// Turns a point of the screen (normalized device coordinates) back into the coordinates of the camera.
layout(location = 3) uniform mat4 uniInverseProjection;
layout(location = 4) uniform vec2 uniInverseScreenSize;
// The direction to the sun in the world and its light (black at night or without a sun).
layout(location = 5) uniform vec3 uniSunDirection;
layout(location = 6) uniform vec3 uniSunColor;
layout(location = 23) uniform vec3 uniCameraPosition;
// How far every point of the water is from the shores (see World::ShoreDistances): 0..1 for 0..MaxShoreDistance
// meters, over the water seen from above from uniShoreCorner (east, north, meters) across uniShoreSize.
layout(binding = 4) uniform sampler2D uniShoreDistances;
layout(location = 25) uniform vec2 uniShoreCorner;
layout(location = 26) uniform vec2 uniShoreSize;

// How much of the sky is covered over each point by piers, bridges and roofs (see World::ShoreDistances::cover), on the
// same grid; and the shadow of the sun of the level (see Renderer::LevelSunShadow), if it is drawn.
layout(binding = 10) uniform sampler2D uniWaterCover;
layout(binding = 15) uniform sampler2DShadow uniLevelSunDepth;
layout(location = 28) uniform bool uniHasLevelSunShadow;
layout(location = 29) uniform mat4 uniWorldToLevelSun;

// The world mirrored in the water this frame (see Renderer::PlanarReflection), at the same places of the screen as the
// water that reflects it; without it (switched off) the reflection probes.
layout(binding = 5) uniform sampler2D uniPlanarReflection;
layout(location = 27) uniform bool uniHasPlanarReflection;

// The fog, as in Lit.frag.
layout(location = 7) uniform vec3 uniFogColor;
layout(location = 8) uniform float uniFogDensity;
layout(location = 9) uniform float uniFogHeightFalloff;
layout(location = 10) uniform float uniFogBaseHeight;
layout(location = 11) uniform float uniCameraHeight;
layout(binding = 11) uniform sampler3D uniFogVolume;
layout(location = 12) uniform bool uniHasFogVolume;
layout(location = 13) uniform vec2 uniFogVolumeDepths;

// The light probes, as in Sprite.frag: the light of the murk and how much of the sun reaches the water.
layout(binding = 6) uniform sampler3D uniProbesRed;
layout(binding = 7) uniform sampler3D uniProbesGreen;
layout(binding = 8) uniform sampler3D uniProbesBlue;
layout(binding = 9) uniform sampler3D uniProbesSun;
layout(location = 14) uniform bool uniHasProbes;
layout(location = 15) uniform vec3 uniProbeCorner;
layout(location = 16) uniform vec3 uniProbeScale;
layout(location = 17) uniform vec3 uniProbeSunColor;
layout(location = 18) uniform vec3 uniProbeCoarseCorner;
layout(location = 19) uniform vec3 uniProbeCoarseScale;
layout(location = 20) uniform vec3 uniProbeFineSize;
layout(location = 21) uniform vec3 uniProbeCoarseSize;

// The reflection probes, as in Lit.frag.
struct ReflectionProbe
{
    vec4 positionAndLayer;
    vec4 boxMinimum;
    vec4 boxMaximum;
};
layout(std430, binding = 5) readonly buffer ReflectionProbes
{
    ReflectionProbe uniReflectionProbes[];
};
layout(binding = 20) uniform samplerCubeArray uniReflections;
layout(location = 22) uniform int uniReflectionProbeCount;
const float ReflectionLevelCount = 6.0;
const float ProbeBoxMargin = 0.1;

layout(location = 0) out vec4 FragColor;

const float Pi = 3.14159265;

// The ripples: two layers of the map running different ways. Their tiles are of sizes that are no multiples of each other
// (9 m and 6.1 m), and the second is turned by 37 degrees: two layers along the same axes made rows of the same pattern
// a few meters apart. Their slopes add up (the x and y of the normals), and the normal is made again from the sum.
const vec2 RippleTileSizes = vec2(9.0, 6.1);
const vec2 RippleSpeed1 = vec2(0.020, 0.012);
const vec2 RippleSpeed2 = vec2(-0.015, 0.024);
const mat2 RippleTurn2 = mat2(0.799, 0.602, -0.602, 0.799);
// How steep the ripples are (1: as in the map) and how far away the water is calm (meters).
const float RippleSlope = 0.35;
const float CalmDistance = 40.0;
// Gusts of wind: patches about GustSize meters across where the ripples are stronger or weaker, drifting slowly, so no
// two parts of the lake look the same.
const float GustSize = 30.0;
const vec2 GustSpeed = vec2(0.6, 0.25);

// The swell: long, low waves under the ripples (a slope of a few percent), so the reflection of the sky sways slowly.
const float SwellSlope = 0.025;

// The waves that run in to everything that comes out of the water (the shores, the piles of the piers, the boats), from
// the distances to it (see World::ShoreDistances): a crest every WaveLength meters, one every WavePeriod seconds, bent and
// uneven along the shore, steep towards it, rising out of the calm water WaveReach meters out.
//
//                    __          __                       the surface is drawn flat: the crests are only its slopes and
//     ____________--/  \____--/   \__ water at its highest   its foam. But each pixel knows the ground under it, so where
//      crest ->             <- swing ->  __.--''''        the water has drawn back below the ground, the ground is drawn:
//     bed ______________________.---''''   the shore      wet, darker. So the edge runs up the shore and back.
//
// The mesh lies at the highest the water gets; the swing goes down from there by up to WaveSwing meters.
const float WaveLength = 1.7;
const float WavePeriod = 3.6;
const float WaveReach = 3.8;
const float WaveSlope = 0.3;
const float WaveSwing = 0.13;
const float MaxShoreDistance = 4.0;

// How dark wet ground is against dry, and how far below the highest water it is wholly wet (meters).
const float WetDarkening = 0.5;
const float WetDepth = 0.03;

// Their foam: along the edge of the water where it is shallower than FoamDepth, round what stands steep in it (a rim
// FoamEdge wide) and on the crests, torn into lace by a smooth noise. The foam of a muddy lake: gray-green, not white.
const float FoamEdge = 0.4;
const float FoamDepth = 0.05;
const vec3 FoamColor = vec3(0.98, 1.0, 0.88);
const float FoamOpacity = 0.85;

// How much of the light of the sky and of the reflection is taken away where the water is wholly covered (under a pier).
const float CoverDarkening = 0.8;
const float CoverReflectionDarkening = 0.5;

// The reflection on murky water: dimmed and tinted by the scum on it (a clean lake would reflect the sky whole), the
// Fresnel at most MaxFresnel, and taken from a surface less rippled than the one the eyes see (FresnelCalm: the part of
// the slope left out), so the ripples do not tear the bright clouds into white blots.
const vec3 ReflectionTint = vec3(0.62, 0.7, 0.6);
const float MaxFresnel = 0.55;
const float FresnelCalm = 0.65;

// How far the ripples shift the reflection of the world, a part of the screen per unit of slope.
const float PlanarDistortion = 0.03;

// How far the ripples shift the bed seen through them, a part of the screen per unit of slope.
const float RefractionStrength = 0.03;

// How much of the light goes out per meter of the murky water, red, green and blue (Beer-Lambert: through d meters
// exp(-d * absorption) is left): green-brown water of a lake, the bed lost from sight within a meter or two.
const vec3 Absorption = vec3(1.6, 1.1, 1.5);

// The reflectance of water seen straight on (Fresnel): 2%, the rest goes in.
const float WaterReflectance = 0.02;

// The same as in Sprite.frag.
vec3 FindProbes(vec3 worldPosition)
{
    vec3 atlasSize = vec3(textureSize(uniProbesSun, 0));
    vec3 fine = (worldPosition - uniProbeCorner) * uniProbeScale;
    bool isInFine = all(greaterThanEqual(fine, vec3(0.0))) && all(lessThanEqual(fine, uniProbeFineSize));
    if (isInFine || uniProbeCoarseSize.x == 0.0)
        return clamp(fine, vec3(0.5), uniProbeFineSize - 0.5) / atlasSize;
    vec3 coarse = clamp((worldPosition - uniProbeCoarseCorner) * uniProbeCoarseScale, vec3(0.5), uniProbeCoarseSize - 0.5);
    return (coarse + vec3(0.0, 0.0, uniProbeFineSize.z)) / atlasSize;
}

// The same as in Lit.frag.
float CalculateFogTransmittance(float distance, float pointHeight)
{
    if (uniFogDensity <= 0.0)
        return 1.0;

    float atEyes = uniFogDensity * exp(-uniFogHeightFalloff * (uniCameraHeight - uniFogBaseHeight));
    float rise = uniFogHeightFalloff * (pointHeight - uniCameraHeight);
    float average = abs(rise) > 1e-4 ? (1.0 - exp(-rise)) / rise : 1.0;
    return exp(-atEyes * distance * average);
}

// A smooth read of the fog volume across the screen (a cubic B-spline over 4 x 4 columns; along the depth linear). Read
// linearly, between the columns 12 pixels apart, the light ran in straight ramps that met at the edges of the columns:
// an edge of a beam, sharp in the volume, showed a grid of squares there. The B-spline bends smoothly through them.
// The 16 texels are read with 4 linear reads: each between two texels of the 4, at the point where the linear mix of
// the two is their two weights (g, the sum of the two weights, times the read).
vec3 SampleFogVolume(vec3 at)
{
    vec2 size = vec2(textureSize(uniFogVolume, 0).xy);
    vec2 coordinates = at.xy * size - 0.5;
    vec2 base = floor(coordinates);
    vec2 f = coordinates - base;

    // The weights of the 4 texels in a row for a point f of the way from the second to the third.
    vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0;
    vec2 w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
    vec2 w3 = f * f * f / 6.0;
    vec2 w2 = 1.0 - w0 - w1 - w3;

    vec2 g0 = w0 + w1;
    vec2 g1 = w2 + w3;
    vec2 low = (base - 0.5 + w1 / g0) / size;
    vec2 high = (base + 1.5 + w3 / g1) / size;

    return g0.y * (g0.x * texture(uniFogVolume, vec3(low.x, low.y, at.z)).rgb +
                   g1.x * texture(uniFogVolume, vec3(high.x, low.y, at.z)).rgb) +
           g1.y * (g0.x * texture(uniFogVolume, vec3(low.x, high.y, at.z)).rgb +
                   g1.x * texture(uniFogVolume, vec3(high.x, high.y, at.z)).rgb);
}

// The same as in Lit.frag.
vec3 CalculateFogColor(float depth)
{
    if (!uniHasFogVolume)
        return uniFogColor;

    float sliceCount = float(textureSize(uniFogVolume, 0).z);
    float slice = log(max(depth, 1e-3) / uniFogVolumeDepths.x) / log(uniFogVolumeDepths.y / uniFogVolumeDepths.x) *
                  (sliceCount - 1.0) - 1.0;
    vec3 at = vec3(gl_FragCoord.xy * uniInverseScreenSize, (slice + 0.5) / sliceCount);
    return uniFogColor * SampleFogVolume(at);
}

// The same as in Lit.frag: what the world reflects into direction at position, from the first probe whose box holds
// position (a = 1), or a = 0.
vec4 ReadReflection(vec3 position, vec3 direction, float roughness)
{
    for (int index = 0; index < uniReflectionProbeCount; ++index)
    {
        ReflectionProbe probe = uniReflectionProbes[index];
        // The walls and the floor of a room lie on the faces of its box, and the position of their pixels, taken back
        // from the eyes, is off by a little that changes with every step: tested exactly, a pixel of the floor would fall
        // in the box of the room and out of it from frame to frame, its reflection jumping between two probes (the floor
        // and the walls flickered). So a point is in the box up to ProbeBoxMargin outside it.
        bool hasBox = probe.boxMinimum.w > 0.5;
        if (hasBox && (any(lessThan(position, probe.boxMinimum.xyz - ProbeBoxMargin)) ||
                       any(greaterThan(position, probe.boxMaximum.xyz + ProbeBoxMargin))))
            continue;

        vec3 lookup = direction;
        if (hasBox)
        {
            vec3 farWalls = mix(probe.boxMinimum.xyz, probe.boxMaximum.xyz, step(0.0, direction));
            vec3 safeDirection = direction + mix(vec3(-1e-5), vec3(1e-5), step(0.0, direction));
            vec3 distances = (farWalls - position) / safeDirection;
            float distance = min(min(distances.x, distances.y), distances.z);
            lookup = position + direction * distance - probe.positionAndLayer.xyz;
        }
        float level = roughness * (ReflectionLevelCount - 1.0);
        return vec4(textureLod(uniReflections, vec4(lookup, probe.positionAndLayer.w), level).rgb, 1.0);
    }
    return vec4(0.0);
}

// Smooth noise 0..1 with a value at every whole point blended between them (value noise): for the gusts, the waves and
// their foam. The value of a point is mixed out of whole numbers: with the usual sin(...) * 43758.5 two cells that share a
// point got different values for it, rounded differently, and the foam was cut along straight lines there.
float Hash(vec2 point)
{
    uvec2 bits = uvec2(ivec2(point)) * uvec2(1597334677u, 3812015801u);
    uint mixed = (bits.x ^ bits.y) * 1597334677u;
    mixed = (mixed ^ (mixed >> 15)) * 2246822519u;
    return float((mixed ^ (mixed >> 13)) >> 8) / 16777215.0;
}

float ValueNoise(vec2 point)
{
    vec2 cell = floor(point);
    vec2 inside = fract(point);
    vec2 blend = inside * inside * (3.0 - 2.0 * inside);
    return mix(mix(Hash(cell), Hash(cell + vec2(1.0, 0.0)), blend.x),
               mix(Hash(cell + vec2(0.0, 1.0)), Hash(cell + vec2(1.0, 1.0)), blend.x), blend.y);
}

// How far the point of the scene at a place of the screen (0..1) is from the eyes, meters along the ray. The depth
// buffer holds 0..1; the normalized device coordinates go -1..1 on every axis, and the inverse of the projection turns
// them back into the coordinates of the camera (divided by w, as the projection divided by it).
vec3 ReadScenePoint(vec2 screen)
{
    float depth = texture(uniSceneDepth, screen).r;
    vec4 point = uniInverseProjection * vec4(vec3(screen, depth) * 2.0 - 1.0, 1.0);
    return point.xyz / point.w;
}

// How far the point is from the nearest shore, 0..MaxShoreDistance meters. place: east and north.
float ReadShore(vec2 place)
{
    return texture(uniShoreDistances, (place - uniShoreCorner) / uniShoreSize).r * MaxShoreDistance;
}

float ReadSceneDistance(vec2 screen)
{
    return length(ReadScenePoint(screen));
}

void main()
{
    vec3 towardsEye = uniCameraPosition - WorldPosition;
    float distance = length(towardsEye);
    towardsEye /= max(distance, 1e-4);

    vec2 screen = gl_FragCoord.xy * uniInverseScreenSize;

    // The map is east-north-up; in the world north is -z (see World::ConvertMapPosition).
    vec2 place = vec2(WorldPosition.x, -WorldPosition.z);

    // The waves running in. The phase of a wave grows with the time and with the distance to the shore, so the places of one
    // phase, the crests, move towards the shore; the noise bends them and lets them come at other times along it.
    float shore = ReadShore(place);
    float isNearShore = 1.0 - smoothstep(25.0, 60.0, distance);
    float wavePhase = 2.0 * Pi * (uniTime / WavePeriod + shore / WaveLength + 1.3 * ValueNoise(place / 5.0));
    // Some waves larger than others.
    float waveSize = 0.55 + 0.45 * ValueNoise(vec2(uniTime / 7.0, 3.0) + place / 11.0);
    // How low the water stands here now: 0 at its highest (the crest of a wave running up), 1 at its lowest.
    float swing = waveSize * (0.5 - 0.5 * cos(wavePhase)) * isNearShore;
    float waterDrop = WaveSwing * swing;

    // The ground behind this pixel: where the ray from the eyes goes on to, and how deep it lies under the water of now.
    // Above the water: the ground itself, dark with wet up to the highest water.
    float groundDistance = ReadSceneDistance(screen);
    float groundHeight = uniCameraPosition.y - towardsEye.y * groundDistance;
    float waterDepth = WorldPosition.y - waterDrop - groundHeight;
    if (waterDepth < 0.0)
    {
        float wet = smoothstep(0.0, WetDepth, WorldPosition.y - groundHeight);
        FragColor = vec4(texture(uniSceneColor, screen).rgb * (1.0 - WetDarkening * wet), 1.0);
        return;
    }

    // The ripples at this point.
    vec3 ripple1 = texture(uniWaterNormals, place / RippleTileSizes.x + RippleSpeed1 * uniTime).xyz * 2.0 - 1.0;
    // The second layer is read in turned coordinates; its slope is turned back (the transpose of a turn is the turn back).
    vec3 ripple2 = texture(uniWaterNormals, RippleTurn2 * place / RippleTileSizes.y + RippleSpeed2 * uniTime).xyz * 2.0 - 1.0;
    vec2 slope2 = transpose(RippleTurn2) * ripple2.xy;

    // Far away a ripple is smaller than a pixel: there the water grows calm, or the glints would flicker and the levels
    // of the mipmaps would show as bands across the lake. The gusts make it stronger or weaker by patches.
    float gust = 0.4 + 1.2 * ValueNoise((place + GustSpeed * uniTime) / GustSize);
    float calm = RippleSlope * gust * (1.0 - smoothstep(0.0, CalmDistance, distance) * 0.9);
    vec2 slope = (ripple1.xy + slope2) * calm;

    // The swell: two long waves (22 m and 35 m) at an angle to each other; the slope of a wave sin(k x - w t) is its
    // derivative, k cos(k x - w t), scaled to SwellSlope.
    slope += SwellSlope * (vec2(0.8, 0.6) * cos(dot(place, vec2(0.8, 0.6)) * (2.0 * Pi / 22.0) - uniTime * 0.9) +
                           vec2(-0.3, 0.95) * cos(dot(place, vec2(-0.3, 0.95)) * (2.0 * Pi / 35.0) - uniTime * 0.6));

    // The crests: narrow (a high power of a wave), growing out of the calm water on their way in. The front of a crest, which
    // looks at the shore, is steep: the slope is the derivative of the crest along the way from the shore, and that way is the
    // gradient of the distances (two reads on each side of the point).
    float crest = 0.0;
    if (shore < WaveReach && isNearShore > 0.0)
    {
        const float Step = 0.4;
        vec2 away = vec2(ReadShore(place + vec2(Step, 0.0)) - ReadShore(place - vec2(Step, 0.0)),
                         ReadShore(place + vec2(0.0, Step)) - ReadShore(place - vec2(0.0, Step)));
        away *= inversesqrt(max(dot(away, away), 1e-6));
        float grown = waveSize * (1.0 - smoothstep(0.35 * WaveReach, WaveReach, shore)) * isNearShore;
        float wave = 0.5 + 0.5 * cos(wavePhase);
        crest = wave * wave * wave * grown;
        // The derivative of wave^3 by the phase is -1.5 wave^2 sin(phase); the normal leans against the slope.
        slope += away * (1.5 * wave * wave * sin(wavePhase) * grown * WaveSlope);
    }
    vec3 normal = normalize(vec3(slope.x, 1.0, -slope.y));

    // The bed through the water, shifted by the ripples. A shifted point that is in front of the water (a pier, a leg)
    // is not under it: then the point straight behind is taken.
    vec2 shifted = screen + normal.xz * RefractionStrength;
    float bedDistance = ReadSceneDistance(shifted);
    if (bedDistance < distance)
    {
        shifted = screen;
        bedDistance = ReadSceneDistance(shifted);
    }
    vec3 bed = texture(uniSceneColor, shifted).rgb;

    // The light in the water: from all around (the probes), and the sun as far as it reaches here.
    float sunSeen = 1.0;
    vec3 aroundLight = uniFogColor;
    if (uniHasProbes)
    {
        vec3 probeCoordinates = FindProbes(WorldPosition + vec3(0.0, 0.3, 0.0));
        aroundLight = max(vec3(texture(uniProbesRed, probeCoordinates).x, texture(uniProbesGreen, probeCoordinates).x,
                               texture(uniProbesBlue, probeCoordinates).x), 0.0) / Pi;
        sunSeen = texture(uniProbesSun, probeCoordinates).r;
    }

    // The shadow of the sun from the map of the whole level: sharp, so a pier or a bridge lays its shape on the water,
    // where the probes (a meter or more apart) only blur it. Outside the map the probes stay.
    if (uniHasLevelSunShadow)
    {
        vec3 onMap = (uniWorldToLevelSun * vec4(WorldPosition + vec3(0.0, 0.02, 0.0), 1.0)).xyz;
        if (all(greaterThanEqual(onMap, vec3(0.0))) && all(lessThanEqual(onMap, vec3(1.0))))
            sunSeen = texture(uniLevelSunDepth, onMap);
    }

    // Under a pier the sky is hidden: less of its light reaches the water.
    float cover = texture(uniWaterCover, (place - uniShoreCorner) / uniShoreSize).r;
    aroundLight *= 1.0 - CoverDarkening * cover;

    // Beer-Lambert: of the light from the bed, exp(-absorption * path) comes through; the rest of the color is the murk,
    // the light scattered back by the silt in the water.
    vec3 through = exp(-Absorption * max(bedDistance - distance, 0.0));
    vec3 murk = texture(uniWaterColor, place / RippleTileSizes.x).rgb * (aroundLight + uniSunColor * (0.5 * sunSeen / Pi));
    vec3 refracted = bed * through + murk * (1.0 - through);

    // The reflection: the ray from the eyes bounced off the ripples, kept above the water.
    vec3 mirrored = reflect(-towardsEye, normal);
    mirrored.y = abs(mirrored.y);
    vec3 reflected;
    if (uniHasPlanarReflection)
    {
        // The ripples shift the reflection sideways and up and down a little, as they tilt the mirror; less far away,
        // where the ripples grow calm.
        // Four reads a little apart: the reflection of a dull, dirty surface is soft.
        vec2 lookup = screen + vec2(normal.x, normal.z) * PlanarDistortion;
        vec2 spread = 2.0 * uniInverseScreenSize;
        reflected = 0.25 * (texture(uniPlanarReflection, lookup + vec2(spread.x, spread.y)).rgb +
                            texture(uniPlanarReflection, lookup + vec2(-spread.x, spread.y)).rgb +
                            texture(uniPlanarReflection, lookup + vec2(spread.x, -spread.y)).rgb +
                            texture(uniPlanarReflection, lookup + vec2(-spread.x, -spread.y)).rgb);
    }
    else
    {
        vec4 probeReflection = ReadReflection(WorldPosition + vec3(0.0, 0.05, 0.0), mirrored, 0.05);
        reflected = probeReflection.a > 0.0 ? probeReflection.rgb : CalculateFogColor(ViewDepth);
    }

    // Fresnel (Schlick): 2% straight on, more at a grazing angle. pow of a negative number is NaN, hence the max.
    vec3 calmNormal = normalize(mix(normal, vec3(0.0, 1.0, 0.0), FresnelCalm));
    float cosine = clamp(dot(calmNormal, towardsEye), 0.0, 1.0);
    float fresnel = WaterReflectance + (MaxFresnel - WaterReflectance) * pow(max(1.0 - cosine, 0.0), 5.0);
    vec3 color = mix(refracted, reflected * ReflectionTint * (1.0 - CoverReflectionDarkening * cover), fresnel);

    // The glint of the sun: a narrow highlight where the ripples bounce the sun into the eyes (Blinn-Phong). The
    // halfway direction never from a zero vector (see Lit.frag).
    vec3 halfwaySum = towardsEye + uniSunDirection;
    vec3 halfway = halfwaySum * inversesqrt(max(dot(halfwaySum, halfwaySum), 1e-12));
    float glint = pow(max(dot(normal, halfway), 0.0), 900.0) * 40.0 * fresnel * max(uniSunDirection.y, 0.0);
    color += uniSunColor * glint * sunSeen;

    // The foam: two drifting noises tear it, a broad one into patches, a fine one into lace.
    float broad = ValueNoise(place / 1.7 + vec2(0.05, 0.03) * uniTime);
    float lace = 0.6 * ValueNoise(place / 0.45 - vec2(0.04, 0.07) * uniTime) + 0.4 * ValueNoise(place / 0.2 + 0.1 * uniTime);
    // Along the moving edge, where the water is only a film over the ground: the thickest right at it.
    float edgeFoam = (1.0 - smoothstep(0.25 * FoamDepth, FoamDepth * (0.7 + broad), waterDepth)) * smoothstep(0.1, 0.4, lace);
    // Round what stands steep in the water (a wall, a pile), where there is no film: wider when a wave comes in.
    float rimWidth = FoamEdge * (0.4 + 0.7 * broad + 0.5 * (1.0 - swing));
    float rimFoam = (1.0 - smoothstep(0.3 * rimWidth, rimWidth, shore)) * smoothstep(0.2, 0.5, lace);
    // On the crests, more the nearer they come, and thin streaks left behind them.
    float crestFoam = smoothstep(0.35, 0.8, crest) * smoothstep(0.25, 0.55, lace) +
                      0.35 * smoothstep(0.1, 0.4, crest) * smoothstep(0.5, 0.75, lace);
    float foam = clamp(max(max(edgeFoam, rimFoam), crestFoam), 0.0, 1.0) * (1.0 - smoothstep(30.0, 60.0, distance));
    vec3 foamLight = FoamColor * (aroundLight + uniSunColor * (0.5 * sunSeen / Pi));
    color = mix(color, foamLight, foam * FoamOpacity);

    // The fog between the eyes and the water.
    float seen = CalculateFogTransmittance(distance, WorldPosition.y);
    color = mix(CalculateFogColor(ViewDepth), color, seen);

    // A broken number is drawn as black, not spread by the bloom (see the end of Lit.frag).
    if (any(isnan(color)) || any(isinf(color)))
        color = vec3(0.0);
    FragColor = vec4(color, 1.0);
}
