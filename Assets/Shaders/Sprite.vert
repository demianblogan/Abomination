#version 460 core

// A corner of a sprite (see Renderer::SpriteRenderer): already in world coordinates, so no model matrix, like DebugLines.

//
// With SOLID (see Renderer::SpriteBlend::Solid) it also places the corner where it was the frame before, as ShadowDepth.vert
// does: Sprite.frag writes how far the pixel moved with the sprite, beyond what the camera explains.

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 2) in vec4 aColor;

layout(location = 1) uniform mat4 uniView;
layout(location = 2) uniform mat4 uniProjection;

layout(location = 0) out vec2 TexCoord;
layout(location = 1) out vec4 Color;

// For the fog (see Sprite.frag): how far the corner is from the eyes, its height in the world and its depth in front of
// the eyes.
layout(location = 2) out float ViewDistance;
layout(location = 3) out float WorldHeight;
layout(location = 4) out float ViewDepth;

// Where the corner is in the world, to find the light probes around it (see Sprite.frag).
layout(location = 5) out vec3 WorldPosition;

#ifdef SOLID
layout(location = 3) in vec3 aPreviousPosition;

// The camera of the frame before, without its jitter, and the corner seen by it: where it is now and where it was.
layout(location = 22) uniform mat4 uniPreviousViewProjection;
layout(location = 6) out vec4 PlaceNow;
layout(location = 7) out vec4 PlaceBefore;
#endif

void main()
{
    TexCoord = aTexCoord;
    Color = aColor;
    vec4 viewPosition = uniView * vec4(aPosition, 1.0);
    ViewDistance = length(viewPosition.xyz);
    WorldHeight = aPosition.y;
    ViewDepth = -viewPosition.z;
    WorldPosition = aPosition;
    gl_Position = uniProjection * viewPosition;
#ifdef SOLID
    PlaceNow = uniPreviousViewProjection * vec4(aPosition, 1.0);
    PlaceBefore = uniPreviousViewProjection * vec4(aPreviousPosition, 1.0);
#endif
}
