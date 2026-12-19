#version 460 core

// The quad of the title of the main menu (see Renderer::MenuTitleRenderer): the band of smoke round the title, made from
// gl_VertexID (no vertex buffer). Its corners in pixels go to the fragment shader, which draws the smoke, the embers, the
// glow and the letters in them.

layout(location = 0) uniform vec2 uniScreenSize;
layout(location = 1) uniform vec4 uniTitleRect;

// The place on the screen, in pixels from the top left.
layout(location = 0) out vec2 outPixel;

void main()
{
    // Two triangles: corners 0 1 2 and 0 2 3 of the band, from (-1, -1) round to (-1, 1).
    const vec2 corners[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0),
                                    vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

    // The band of smoke reaches beyond the picture of the title: 0.7 of its width and its whole height on each side of
    // the middle of the letters, wider than the ellipse the smoke fades out at (see Band in MenuTitle.frag).
    vec2 center = uniTitleRect.xy + uniTitleRect.zw * 0.5;
    vec2 halfSize = vec2(uniTitleRect.z * 0.7, uniTitleRect.w * 1.0);
    outPixel = center + corners[gl_VertexID] * halfSize;

    // Pixels (y down) to the clip space of OpenGL (y up, -1..1).
    vec2 clip = outPixel / uniScreenSize * 2.0 - 1.0;
    gl_Position = vec4(clip.x, -clip.y, 0.0, 1.0);
}
