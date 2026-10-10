#version 460 core

// The texture of a sprite tinted by its color. The blending (see Renderer::SpriteBlend) mixes it with what is behind.
// The fog between the sprite and the eyes covers it like any surface (see Lit.frag).

layout(location = 0) in vec2 TexCoord;
layout(location = 1) in vec4 Color;
layout(location = 2) in float ViewDistance;
layout(location = 3) in float WorldHeight;

layout(binding = 0) uniform sampler2D uniAlbedoTexture;

// The fog (see Renderer::Fog; density 0: no fog) and the height of the eyes in the world.
layout(location = 3) uniform vec3 uniFogColor;
layout(location = 4) uniform float uniFogDensity;
layout(location = 5) uniform float uniFogHeightFalloff;
layout(location = 6) uniform float uniFogBaseHeight;
layout(location = 7) uniform float uniCameraHeight;

// Whether the sprites drawn now add their light (fire, sparks) instead of covering what is behind (smoke, blood).
layout(location = 8) uniform bool uniIsAdditive;

layout(location = 0) out vec4 FragColor;

// An sRGB number (0..1) as a linear value, by the exact formula of the standard (the same as
// Renderer::ConvertSRGBToLinear): the colors given in the code are sRGB, the way they were picked, but the scene is drawn
// in linear values.
vec3 ConvertSRGBToLinear(vec3 color)
{
    vec3 straight = color / 12.92;
    vec3 curved = pow((color + 0.055) / 1.055, vec3(2.4));
    return mix(curved, straight, lessThanEqual(color, vec3(0.04045)));
}

// The same as in Lit.frag (and Renderer::CalculateFogTransmittance): how much of the sprite is still seen through the fog.
float CalculateFogTransmittance(float distance, float pointHeight)
{
    if (uniFogDensity <= 0.0)
        return 1.0;

    float atEyes = uniFogDensity * exp(-uniFogHeightFalloff * (uniCameraHeight - uniFogBaseHeight));
    float rise = uniFogHeightFalloff * (pointHeight - uniCameraHeight);
    float average = abs(rise) > 1e-4 ? (1.0 - exp(-rise)) / rise : 1.0;
    return exp(-atEyes * distance * average);
}

void main()
{
    // The texture is sRGB and read as linear values (see Renderer::TextureEncoding); the tint is converted here.
    vec4 color = texture(uniAlbedoTexture, TexCoord) * vec4(ConvertSRGBToLinear(Color.rgb), Color.a);

    // Fully transparent pixels change nothing on the screen; throwing them away saves the work of blending them.
    if (color.a < 0.01)
        discard;

    // A sprite that covers takes the color of the fog where it is not seen; a sprite of light only grows dimmer: the fog
    // in front of a flame hides its light, it does not paint the flame green.
    float seen = CalculateFogTransmittance(ViewDistance, WorldHeight);
    color.rgb = uniIsAdditive ? color.rgb * seen : mix(uniFogColor, color.rgb, seen);

    FragColor = color;
}
