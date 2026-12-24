#version 460 core

// A copy of a model that makes the line around it (see Renderer::DrawModelOutlines): moved a little on the screen, and
// flattened onto the depth of the back of the model, so the model covers all of it but the edge.

layout(location = 0) in vec3 aPosition;

layout(location = 0) uniform mat4 uniModel;
layout(location = 1) uniform mat4 uniView;
layout(location = 2) uniform mat4 uniProjection;

// How far the copy is moved on the screen (the whole screen is 2 wide and high), and how deep it lies: meters in front of
// the eyes.
layout(location = 3) uniform vec2 uniShift;
layout(location = 4) uniform float uniDepth;

void main()
{
    gl_Position = uniProjection * uniView * uniModel * vec4(aPosition, 1.0);

    // The screen divides x, y and z by w: a move on the screen is multiplied by w first, and the depth of a point uniDepth
    // meters in front of the eyes, already divided, too.
    gl_Position.xy += uniShift * gl_Position.w;
    vec4 back = uniProjection * vec4(0.0, 0.0, -uniDepth, 1.0);
    gl_Position.z = back.z / back.w * gl_Position.w;
}
