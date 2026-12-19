#version 460 core

// Places the vertices of a mesh for the shadow map of a light (see Renderer/ShadowMap.h): the scene seen from the light,
// only its depth. The same placing as Lit.vert (the joints of a skinned mesh, the wind of the grass), so a shadow lies
// exactly under what throws it; nothing for the lighting. uniView and uniProjection are those of the light.
//
// With MOTION (the depth prepass, see DrawDepthPrepass) it also places the vertex where it was the frame before: with the
// placement, the joints and the wind of then (see Renderer::ObjectMotion). ShadowDepth.frag writes how far the pixel moved
// with its object, beyond what the camera explains.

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
// A swaying model (a bush): the height of its foot in the world and its height (meters); a height of 0 for the grass.
layout(location = 70) uniform vec2 uniWindHeights;

layout(std430, binding = 0) readonly buffer JointMatrices
{
    mat4 uniJointMatrices[];
};

// For the cut-out shapes of textures (the blades of grass, the holes of a grille): see ShadowDepth.frag.
layout(location = 0) out vec2 TexCoord;

#ifdef MOTION
// The frame before: the placement of the object, the camera without its jitter, the time of the wind and the joints.
layout(location = 76) uniform mat4 uniPreviousModel;
layout(location = 77) uniform mat4 uniPreviousViewProjection;
layout(location = 78) uniform float uniPreviousWindTime;

layout(std430, binding = 6) readonly buffer PreviousJointMatrices
{
    mat4 uniPreviousJointMatrices[];
};

// Both seen by the camera of the frame before: the point where it is now, and where it was. Their difference on the
// screen is the motion of the object alone; the camera's own motion is added later from the depth (see
// TemporalAntiAliasing.comp), so whatever is drawn over this pixel afterwards (a blade of grass) still moves with the
// camera by its own depth.
layout(location = 1) out vec4 PlaceNow;
layout(location = 2) out vec4 PlaceBefore;
#endif

// Computed exactly as in Lit.vert (see there): the depth prepass and the lit pass after it must agree to the last bit.
invariant gl_Position;

#ifdef MOTION
// The point of the mesh in the world, placed by model and skin, swayed by the wind of windTime: the same steps as in main()
// (which stays written out as in Lit.vert, for the invariance above).
vec4 PlaceInWorld(mat4 model, mat4 skin, float windTime)
{
    vec4 worldPosition = model * skin * vec4(aPosition, 1.0);
    if (uniWindSway > 0.0)
    {
        bool isModel = uniWindHeights.y > 0.0;
        float phase = isModel ? dot(model[3].xz, vec2(0.9, 0.6)) + dot(worldPosition.xz, vec2(0.25, 0.2))
                              : dot(worldPosition.xz, vec2(0.9, 0.6));
        float up = isModel ? clamp((worldPosition.y - uniWindHeights.x) / uniWindHeights.y, 0.0, 1.0) : aTexCoord.y;
        float gust = 0.75 + 0.25 * sin(windTime * 0.4 + phase * 0.15);
        vec2 sway = vec2(sin(windTime * 1.7 + phase), 0.5 * sin(windTime * 1.1 + phase * 1.3));
        worldPosition.xz += sway * (uniWindSway * gust * up * up);
    }
    return worldPosition;
}
#endif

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
        // A bush sways as one, by the place of its origin, with a little of the place of the vertex: its twigs rustle a
        // little apart. A tuft of grass sways by its own place. The share of the sway: 0 at the foot, 1 at the top, squared
        // (a bush bends, rather than tilts).
        bool isModel = uniWindHeights.y > 0.0;
        float phase = isModel ? dot(uniModel[3].xz, vec2(0.9, 0.6)) + dot(worldPosition.xz, vec2(0.25, 0.2))
                              : dot(worldPosition.xz, vec2(0.9, 0.6));
        float up = isModel ? clamp((worldPosition.y - uniWindHeights.x) / uniWindHeights.y, 0.0, 1.0) : aTexCoord.y;
        float gust = 0.75 + 0.25 * sin(uniWindTime * 0.4 + phase * 0.15);
        vec2 sway = vec2(sin(uniWindTime * 1.7 + phase), 0.5 * sin(uniWindTime * 1.1 + phase * 1.3));
        worldPosition.xz += sway * (uniWindSway * gust * up * up);
    }

    TexCoord = aTexCoord;
    // In the order of Lit.vert: first into the coordinates of the camera, then the projection.
    vec4 viewPosition = uniView * worldPosition;
    gl_Position = uniProjection * viewPosition;

#ifdef MOTION
    mat4 previousSkin = mat4(1.0);
    if (uniIsSkinned)
    {
        previousSkin = aWeights.x * uniPreviousJointMatrices[aJoints.x] + aWeights.y * uniPreviousJointMatrices[aJoints.y] +
                       aWeights.z * uniPreviousJointMatrices[aJoints.z] + aWeights.w * uniPreviousJointMatrices[aJoints.w];
    }
    PlaceNow = uniPreviousViewProjection * PlaceInWorld(uniModel, skin, uniWindTime);
    PlaceBefore = uniPreviousViewProjection * PlaceInWorld(uniPreviousModel, previousSkin, uniPreviousWindTime);
#endif
}
