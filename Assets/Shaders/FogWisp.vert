#version 460 core

// The box around a wisp of fog (see Renderer::FogWispRenderer), one instance a wisp. Only its far sides are drawn: they
// are seen from outside the wisp and from inside it alike. FogWisp.frag works out the fog on the way to them.

struct Wisp
{
    // xyz the middle of its foot in the world, w how high it reaches over it (meters).
    vec4 footAndHeight;

    // xy how far it reaches along its two level axes (meters), zw the cosine and sine of its turn around the vertical.
    vec4 reachAndTurn;

    // xy which part of the noise it shows, z how much fog it holds (per meter, where it is thickest).
    vec4 patternAndDensity;
};
layout(std430, binding = 7) readonly buffer Wisps
{
    Wisp uniWisps[];
};

layout(location = 1) uniform mat4 uniView;
layout(location = 2) uniform mat4 uniProjection;

layout(location = 0) out vec3 WorldPosition;
layout(location = 1) flat out int WispIndex;

// The 12 triangles of a box, counterclockwise from outside. Corner n: bit 0 its x, bit 1 its y, bit 2 its z (0 the low
// side, 1 the high one).
const int Corners[36] = int[](0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5, 0, 1, 5, 0, 5, 4,
                              2, 6, 7, 2, 7, 3);

// How far under its foot the box reaches, of its height: the ground there is seldom quite level. Farther down there is
// only earth, so nothing is lost.
const float BelowFoot = 0.35;

void main()
{
    Wisp wisp = uniWisps[gl_InstanceID];
    int corner = Corners[gl_VertexID];
    vec3 side = vec3((corner & 1) != 0 ? 1.0 : -1.0, (corner & 2) != 0 ? 1.0 : -BelowFoot, (corner & 4) != 0 ? 1.0 : -1.0);
    vec2 level = side.xz * wisp.reachAndTurn.xy;
    vec2 turn = wisp.reachAndTurn.zw;
    WorldPosition = wisp.footAndHeight.xyz + vec3(level.x * turn.x - level.y * turn.y, side.y * wisp.footAndHeight.w,
                                                  level.x * turn.y + level.y * turn.x);
    WispIndex = gl_InstanceID;
    gl_Position = uniProjection * uniView * vec4(WorldPosition, 1.0);
}
