#version 460 core

// The quad of a patch of fog behind an item of a menu (see Renderer::MenuFogRenderer), made from gl_VertexID (no vertex
// buffer): the box of the item, made wider and taller so the fog can fade out softly round it. Its corners in pixels go
// to the fragment shader.

layout(location = 0) uniform vec2 uniScreenSize;
layout(location = 1) uniform vec4 uniRect;

// The place on the screen, in pixels from the top left.
layout(location = 0) out vec2 outPixel;

void main()
{
    // Two triangles: corners 0 1 2 and 0 2 3 of the quad, from (-1, -1) round to (-1, 1).
    const vec2 corners[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0),
                                    vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

    // Half the box, 0.6 of its width and 1.5 of its height each way from its middle (see the ellipse in MenuFog.frag).
    vec2 center = uniRect.xy + uniRect.zw * 0.5;
    vec2 halfSize = uniRect.zw * vec2(0.6, 1.5);
    outPixel = center + corners[gl_VertexID] * halfSize;

    // Pixels (y down) to the clip space of OpenGL (y up, -1..1).
    vec2 clip = outPixel / uniScreenSize * 2.0 - 1.0;
    gl_Position = vec4(clip.x, -clip.y, 0.0, 1.0);
}
