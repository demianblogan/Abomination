#version 460 core

// A wisp of fog as a real volume: a low dome of fog lying on the ground, thickest in the middle of its foot and thinning
// out to nothing at its surface. For every pixel the way of the look through the dome is found, from where it enters (or
// from the eyes, inside the dome) to where it leaves or meets the world, and the fog on that way is added up. So nothing
// turns towards the eyes, walking through it the fog is all around, and it thins out by itself where a wall or the ground
// cuts the way short.

struct Wisp
{
    vec4 footAndHeight;
    vec4 reachAndTurn;
    vec4 patternAndDensity;
};
layout(std430, binding = 7) readonly buffer Wisps
{
    Wisp uniWisps[];
};

layout(location = 0) in vec3 WorldPosition;
layout(location = 1) flat in int WispIndex;

layout(location = 1) uniform mat4 uniView;
layout(location = 2) uniform mat4 uniProjection;

// The color of the fog of the map (see Renderer::Fog) and the eyes in the world.
layout(location = 3) uniform vec3 uniFogColor;
layout(location = 4) uniform vec3 uniCameraPosition;

// The fog volume of the frame, for how brightly the fog is lit (see CalculateFogColor of Lit.frag): whether there is one,
// 1 / the size of the scene in pixels, the depths of its first and last slices.
layout(binding = 11) uniform sampler3D uniFogVolume;
layout(location = 5) uniform bool uniHasFogVolume;
layout(location = 6) uniform vec2 uniInverseScreenSize;
layout(location = 7) uniform vec2 uniFogVolumeDepths;

// The seconds the wind has blown, and how much brighter than the fog of the map the wisps are.
layout(location = 8) uniform float uniWindTime;
layout(location = 9) uniform float uniBrightness;

// Lumps of noise that tile (see Tools/TextureGenerator/FogTextures.cs), and the depth of the scene at half its size (see
// Renderer::SceneDepthCopy).
layout(binding = 0) uniform sampler2D uniNoise;
layout(binding = 1) uniform sampler2D uniSceneDepth;

layout(location = 0) out vec4 FragColor;

// How many points of the way the fog is read at. The fog changes slowly and is nothing at the ends of the way, so a few
// are enough, and no bands are seen.
const int StepCount = 6;

// How lumpy the fog is at a point of the wisp (meters from its foot), 0..1: two layers of the noise lying level, 11 m and
// 4 m to a tile, drifting apart, so the wisp churns slowly. Higher up they are read a little aside: the lumps lean, and
// are not columns.
float CalculateLumps(vec3 fromFoot, vec2 pattern)
{
    vec2 start = pattern * vec2(0.37, 0.61);
    vec2 large = fromFoot.xz / 11.0 + fromFoot.y * vec2(0.05, 0.03) + uniWindTime * vec2(0.012, 0.005);
    vec2 fine = fromFoot.zx / 4.0 + fromFoot.y * vec2(-0.09, 0.12) - uniWindTime * vec2(0.021, 0.011);
    float noise = 0.65 * textureLod(uniNoise, start + large, 0.0).r + 0.35 * textureLod(uniNoise, start.yx + fine, 0.0).r;
    return smoothstep(0.33, 0.75, noise);
}

void main()
{
    Wisp wisp = uniWisps[WispIndex];
    vec3 look = normalize(WorldPosition - uniCameraPosition);

    // The look in the space where the dome is a ball of radius 1 around 0: turned back by the turn of the wisp and
    // divided by how far it reaches along every axis. A straight line stays straight, and a meter of the look stays the
    // same number (the direction is scaled, not made of length 1 again).
    vec2 turn = wisp.reachAndTurn.zw;
    vec3 reach = vec3(wisp.reachAndTurn.x, wisp.footAndHeight.w, wisp.reachAndTurn.y);
    vec3 fromFoot = uniCameraPosition - wisp.footAndHeight.xyz;
    vec3 origin = vec3(dot(fromFoot.xz, turn), fromFoot.y, dot(fromFoot.xz, vec2(-turn.y, turn.x))) / reach;
    vec3 direction = vec3(dot(look.xz, turn), look.y, dot(look.xz, vec2(-turn.y, turn.x))) / reach;

    // Where the look enters the ball and leaves it: the solutions t of |origin + t direction| = 1.
    float a = dot(direction, direction);
    float b = dot(origin, direction);
    float discriminant = b * b - a * (dot(origin, origin) - 1.0);
    if (discriminant <= 0.0)
        discard;
    float root = sqrt(discriminant);
    float enter = max((-b - root) / a, 0.0);
    float leave = (-b + root) / a;

    // Not beyond the world: its distance along the look. The projection turned the depth L (meters in front of the eyes)
    // into -P[2][2] + P[3][2] / L (from -1 to 1), so L = P[3][2] / (depth + P[2][2]); a meter of the look is as deep as its
    // part along the forward axis of the camera (the third row of the view matrix, negated).
    float depth = texture(uniSceneDepth, gl_FragCoord.xy * uniInverseScreenSize).r * 2.0 - 1.0;
    float depthPerMeter = max(-dot(look, vec3(uniView[0][2], uniView[1][2], uniView[2][2])), 1e-3);
    leave = min(leave, uniProjection[3][2] / (depth + uniProjection[2][2]) / depthPerMeter);
    if (leave <= enter)
        discard;

    // The fog on the way, added up at the middles of StepCount even pieces: (1 - r^2)^2 at r from the middle of the ball
    // (1 there, 0 at its surface, smooth at both), broken up into lumps.
    float stepLength = (leave - enter) / float(StepCount);
    float fog = 0.0;
    float weightedWay = 0.0;
    for (int index = 0; index < StepCount; ++index)
    {
        float way = enter + (float(index) + 0.5) * stepLength;
        vec3 inBall = origin + direction * way;
        float inside = max(1.0 - dot(inBall, inBall), 0.0);
        float amount = inside * inside * CalculateLumps(fromFoot + look * way, wisp.patternAndDensity.xy);
        fog += amount;
        weightedWay += amount * way;
    }

    // How much of what is behind it hides: fog hides the same part of the light on every meter, so exp of its sum.
    float alpha = 1.0 - exp(-fog * stepLength * wisp.patternAndDensity.z);
    if (alpha < 0.004)
        discard;

    // The color of the fog of the map where most of the wisp's fog on the way is. The fog of the map in front of it needs
    // no counting: it has the same color and is mixed over the scene behind already, so the wisp only hides a part more.
    vec3 color = uniFogColor;
    if (uniHasFogVolume)
    {
        float sliceCount = float(textureSize(uniFogVolume, 0).z);
        float viewDepth = weightedWay / fog * depthPerMeter;
        float slice = log(max(viewDepth, 1e-3) / uniFogVolumeDepths.x) / log(uniFogVolumeDepths.y / uniFogVolumeDepths.x) *
                      (sliceCount - 1.0) - 1.0;
        color *= texture(uniFogVolume, vec3(gl_FragCoord.xy * uniInverseScreenSize, (slice + 0.5) / sliceCount)).rgb;
    }
    FragColor = vec4(color * uniBrightness, alpha);
}
