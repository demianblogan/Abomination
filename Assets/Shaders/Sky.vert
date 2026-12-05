#version 460 core

// The faces of sky brushes (see Renderer::SkySurface). They are placed like every surface of the level, so they hide
// what is behind them and are hidden by what is in front; but what they show does not depend on where on the face a
// pixel is, only on the direction it is seen in from the eyes: the sky is infinitely far, so it does not move when the
// player walks, only when the player turns.

layout(location = 0) in vec3 aPosition;

layout(location = 0) uniform mat4 uniModel;
layout(location = 1) uniform mat4 uniView;
layout(location = 2) uniform mat4 uniProjection;

// Where the eyes are, in the world.
layout(location = 3) uniform vec3 uniCameraPosition;

// From the eyes to the vertex, in the axes of the world (not normalized: interpolated between the vertices, the
// direction stays right for every pixel, and the fragment shader normalizes it).
layout(location = 0) out vec3 WorldDirection;

void main()
{
    vec4 worldPosition = uniModel * vec4(aPosition, 1.0);
    WorldDirection = worldPosition.xyz - uniCameraPosition;
    gl_Position = uniProjection * uniView * worldPosition;
}
