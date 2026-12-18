#version 460 core

// The quad of the weapon wheel (see Renderer::WeaponWheelRenderer): a square round the ring, a little larger for the
// segment slid out and its glow, made from gl_VertexID (no vertex buffer). Its corners in pixels go to the fragment
// shader, which draws the ring in them.

layout(location = 0) uniform vec2 uniScreenSize;
layout(location = 1) uniform vec2 uniCenter;
layout(location = 2) uniform vec2 uniRadii;
layout(location = 3) uniform float uniPixelSize;

// The place on the screen, in pixels from the top left.
layout(location = 0) out vec2 outPixel;

void main()
{
    // Two triangles: corners 0 1 2 and 0 2 3 of the square, from (-1, -1) round to (-1, 1).
    const vec2 corners[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0),
                                    vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));
    float halfSize = uniRadii.x + 16.0 * uniPixelSize;
    outPixel = uniCenter + corners[gl_VertexID] * halfSize;

    // Pixels (y down) to the clip space of OpenGL (y up, -1..1).
    vec2 clip = outPixel / uniScreenSize * 2.0 - 1.0;
    gl_Position = vec4(clip.x, -clip.y, 0.0, 1.0);
}
