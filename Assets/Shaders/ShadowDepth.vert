#version 460 core

// Places the vertices of a mesh for the shadow map of a light (see Renderer/ShadowMap.h): the scene seen from the light,
// only its depth. The same placing as Lit.vert (the joints of a skinned mesh, the wind of the grass), so a shadow lies
// exactly under what throws it; nothing for the lighting. uniView and uniProjection are those of the light.

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aTexCoord;
layout(location = 3) in uvec4 aJoints;
layout(location = 4) in vec4 aWeights;

layout(location = 0) uniform mat4 uniModel;
layout(location = 1) uniform mat4 uniView;
layout(location = 2) uniform mat4 uniProjection;
layout(location = 3) uniform bool uniIsSkinned;
layout(location = 33) uniform float uniWindSway;
layout(location = 34) uniform float uniWindTime;

layout(std430, binding = 0) readonly buffer JointMatrices
{
    mat4 uniJointMatrices[];
};

// For the cut-out shapes of textures (the blades of grass, the holes of a grille): see ShadowDepth.frag.
layout(location = 0) out vec2 TexCoord;

void main()
{
    mat4 skin = mat4(1.0);
    if (uniIsSkinned)
    {
        skin = aWeights.x * uniJointMatrices[aJoints.x] + aWeights.y * uniJointMatrices[aJoints.y] +
               aWeights.z * uniJointMatrices[aJoints.z] + aWeights.w * uniJointMatrices[aJoints.w];
    }
    vec4 worldPosition = uniModel * skin * vec4(aPosition, 1.0);

    // The wind, as in Lit.vert: the shadow of a blade of grass sways with the blade.
    if (uniWindSway > 0.0)
    {
        float phase = dot(worldPosition.xz, vec2(0.9, 0.6));
        float gust = 0.75 + 0.25 * sin(uniWindTime * 0.4 + phase * 0.15);
        vec2 sway = vec2(sin(uniWindTime * 1.7 + phase), 0.5 * sin(uniWindTime * 1.1 + phase * 1.3));
        worldPosition.xz += sway * (uniWindSway * gust * aTexCoord.y * aTexCoord.y);
    }

    TexCoord = aTexCoord;
    gl_Position = uniProjection * uniView * worldPosition;
}
