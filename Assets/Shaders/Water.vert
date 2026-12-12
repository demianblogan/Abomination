#version 460 core

// The surface of the water (see Renderer::WaterRenderer): its vertices are already in the world (meters), flat at the height
// of the water.

layout(location = 0) in vec3 aPosition;

layout(location = 0) uniform mat4 uniView;
layout(location = 1) uniform mat4 uniProjection;

layout(location = 0) out vec3 WorldPosition;
layout(location = 1) out float ViewDepth;

void main()
{
    WorldPosition = aPosition;
    vec4 viewPosition = uniView * vec4(aPosition, 1.0);
    // The camera looks along -z: the distance in front of it is -z.
    ViewDepth = -viewPosition.z;
    gl_Position = uniProjection * viewPosition;
}
