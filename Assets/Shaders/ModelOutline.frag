#version 460 core

// The flat color of the line around a model (see Renderer::DrawModelOutlines).

layout(location = 5) uniform vec3 uniColor;

// The exposure Present multiplies the scene by, to divide the color by, so the line is as bright on the screen in a dark
// hall as in the sun (the same as in Sprite.frag).
layout(location = 6) uniform float uniExposureToCancel;
layout(location = 7) uniform bool uniCancelsEyeAdaptation;
layout(std430, binding = 4) readonly buffer Exposure
{
    float adaptedStops;
    float targetStops;
    float averageStops;
    float unused;
} uniEyeAdaptation;

layout(location = 0) out vec4 FragColor;

void main()
{
    float exposure = uniExposureToCancel * (uniCancelsEyeAdaptation ? exp2(uniEyeAdaptation.adaptedStops) : 1.0);
    FragColor = vec4(uniColor / max(exposure, 1e-4), 1.0);
}
