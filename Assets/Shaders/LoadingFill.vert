#version 460 core

// The quad of the fill of the loading groove (see Renderer::LoadingFillRenderer), made from gl_VertexID (no vertex
// buffer): exactly the slot of the groove. Where in the slot a corner is goes to the fragment shader.

layout(location = 0) uniform vec2 uniScreenSize;
layout(location = 1) uniform vec4 uniRect;

// 0..1 along the slot (left to right) and across it (bottom to top).
layout(location = 0) out vec2 outSlot;

void main()
{
    // Two triangles: corners 0 1 2 and 0 2 3 of the quad, from (0, 0) round to (0, 1).
    const vec2 corners[6] = vec2[6](vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0),
                                    vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0));
    outSlot = corners[gl_VertexID];

    // The slot in pixels from the top left: its bottom left corner is (x, y + height).
    vec2 pixel = vec2(uniRect.x + outSlot.x * uniRect.z, uniRect.y + (1.0 - outSlot.y) * uniRect.w);

    // Pixels (y down) to the clip space of OpenGL (y up, -1..1).
    vec2 clip = pixel / uniScreenSize * 2.0 - 1.0;
    gl_Position = vec4(clip.x, -clip.y, 0.0, 1.0);
}
