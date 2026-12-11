#version 460 core

// One triangle over the whole screen, from gl_VertexID alone: the same as Present.vert (see there).

void main()
{
    vec2 corner = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
