#version 460 core

// The color of the sky in the direction a pixel is seen in (see Sky.vert). For now a plain gradient from the horizon to
// the top, in the sickly green of Episode 1; the painted sky and its clouds come next.

layout(location = 0) in vec3 WorldDirection;

layout(location = 0) out vec4 FragColor;

// sRGB, as picked, converted below: the scene is drawn in linear values (see Present.frag).
const vec3 HorizonColor = vec3(0.42, 0.45, 0.36);
const vec3 TopColor = vec3(0.16, 0.19, 0.17);

vec3 ConvertSRGBToLinear(vec3 color)
{
    vec3 straight = color / 12.92;
    vec3 curved = pow((color + 0.055) / 1.055, vec3(2.4));
    return mix(curved, straight, lessThanEqual(color, vec3(0.04045)));
}

void main()
{
    // How high the direction looks: 0 at the horizon, 1 straight up (below the horizon, the horizon color).
    float height = max(normalize(WorldDirection).y, 0.0);
    vec3 color = mix(HorizonColor, TopColor, sqrt(height));
    FragColor = vec4(ConvertSRGBToLinear(color), 1.0);
}
