#pragma once

#include <cstdint>

// The numbers the C++ code and the shaders agree on. A shader gives every input, uniform and texture a fixed number
// (layout(location = N), layout(binding = N)), and the C++ code uses the same number instead of asking OpenGL for it
// by name at run time. All of them are here, so a change is made in one place, together with the shaders listed.
namespace Abomination::Renderer
{
    // --- Meshes: Lit, Wireframe and the fallback program of ShaderStore ---

    // Vertex inputs: layout(location = N) in ... . They follow the layout of MeshVertex (see Mesh::Create); a shader may
    // leave out what it does not need (Wireframe reads only the position).
    inline constexpr std::uint32_t MeshPositionAttribute = 0;
    inline constexpr std::uint32_t MeshTexCoordAttribute = 1;
    inline constexpr std::uint32_t MeshNormalAttribute = 2;

    // A skinned mesh has two more inputs, from its second vertex buffer (see VertexSkin): the joints that pull a vertex
    // (uvec4) and how much (vec4). A rigid mesh leaves them disabled, and the shader does not read them.
    inline constexpr std::uint32_t MeshJointsAttribute = 3;
    inline constexpr std::uint32_t MeshWeightsAttribute = 4;

    // The tangent of a vertex (vec4, see MeshVertex::tangent), for normal maps. Every mesh has it.
    inline constexpr std::uint32_t MeshTangentAttribute = 5;

    // Where the vertex lies in the lightmap of the level (vec2, see MeshVertex::lightmapTexCoord).
    inline constexpr std::uint32_t MeshLightmapTexCoordAttribute = 6;

    // The fires of the face of the level a vertex belongs to (4 bytes read as byte / 255, see MeshVertex::fires).
    inline constexpr std::uint32_t MeshFiresAttribute = 7;

    // The uniform that tells Lit and Wireframe whether the mesh is skinned: layout(location = 3) uniform bool.
    inline constexpr std::uint32_t IsSkinnedUniform = 3;

    // The matrices of the joints of a skinned mesh (see CalculateSkinningMatrices), read by the vertex shader from a
    // shader storage buffer: layout(std430, binding = 0) readonly buffer. Unlike a uniform array, it has no small size
    // limit, and the whole array is uploaded with one call.
    inline constexpr std::uint32_t JointMatricesStorageBinding = 0;
    // The same for the pose of the frame before, read by the variant MOTION of ShadowDepth.vert (see ObjectMotion).
    inline constexpr std::uint32_t PreviousJointMatricesStorageBinding = 6;

    // The texture unit of uniAlbedoTexture: layout(binding = 0) uniform sampler2D. Also the color of a Lit material.
    inline constexpr std::uint32_t AlbedoTextureUnit = 0;

    // --- Lit: the maps and numbers of a material (see Renderer::Material) and the light of the scene ---

    // The other maps of the material: layout(binding = N) uniform sampler2D.
    inline constexpr std::uint32_t NormalTextureUnit = 1;
    inline constexpr std::uint32_t MetalRoughnessTextureUnit = 2;
    inline constexpr std::uint32_t EmissiveTextureUnit = 3;
    inline constexpr std::uint32_t HeightTextureUnit = 4;

    // The factors of the material: vec4 color, float roughness, float metalness, vec3 emission.
    inline constexpr std::uint32_t BaseColorFactorUniform = 4;
    inline constexpr std::uint32_t RoughnessFactorUniform = 5;
    inline constexpr std::uint32_t MetalnessFactorUniform = 6;
    inline constexpr std::uint32_t EmissiveFactorUniform = 7;

    // The light of the scene (see Renderer::SceneLighting), in the coordinates of the camera: vec3 direction towards the
    // sun, vec3 its light, vec3 the light from everywhere.
    inline constexpr std::uint32_t SunDirectionUniform = 8;
    inline constexpr std::uint32_t SunColorUniform = 9;
    inline constexpr std::uint32_t AmbientColorUniform = 10;

    // What the fragment shader shows: the value of Renderer::ShadingView (int).
    inline constexpr std::uint32_t ShadingViewUniform = 11;

    // How deep the relief of parallax occlusion mapping goes (float, texture coordinates; 0 none): the depth of the
    // material times the scale of the Lighting window.
    inline constexpr std::uint32_t ParallaxDepthUniform = 12;

    // Whether highlights are widened where the normal changes fast from pixel to pixel (bool, see Lit.frag), and how many
    // steps parallax takes into the relief (int).
    inline constexpr std::uint32_t SpecularAntiAliasingUniform = 13;
    inline constexpr std::uint32_t ParallaxStepCountUniform = 14;

    // The lights of the frame (see LightBuffer): a shader storage buffer of ShaderLight, layout(std430, binding = 1)
    // readonly buffer, and how many of them it holds (int).
    inline constexpr std::uint32_t LightsStorageBinding = 1;
    inline constexpr std::uint32_t LightCountUniform = 15;

    // The fog (see Renderer::Fog and CalculateFogTransmittance): vec3 color, float density, float height falloff, float
    // base height, and the height of the eyes in the world (float). Sprite.frag has them too, at its own locations.
    inline constexpr std::uint32_t FogColorUniform = 16;
    inline constexpr std::uint32_t FogDensityUniform = 17;
    inline constexpr std::uint32_t FogHeightFalloffUniform = 18;
    inline constexpr std::uint32_t FogBaseHeightUniform = 19;
    inline constexpr std::uint32_t CameraHeightUniform = 20;

    // The size of the lightmap in luxels (vec2), for the debug view of its grid (see Renderer::ShadingView).
    inline constexpr std::uint32_t LightmapSizeUniform = 21;

    // The baked lightmap of the level (see Renderer/Lightmap.h) and whether this mesh is lit by it: the faces of the level
    // are, once a lightmap is baked; models and the weapon are not (bool). A mesh lit by the lightmap skips the static
    // lights and the sun, whose light the lightmap already holds.
    inline constexpr std::uint32_t LightmapTextureUnit = 5;
    inline constexpr std::uint32_t UsesLightmapUniform = 22;

    // The light probes of the level (see Renderer::LightProbeVolume): its five 3D textures, whether the level has them
    // (bool: once it is baked; they then light the meshes without a lightmap, the models and the weapon, and the fog in
    // front of every mesh), the matrix from the coordinates of the camera into the world (mat4, to find the probes of a
    // pixel), where the box of the probes begins and its scale (vec3, see LightProbeVolume), the light of the sun (vec3:
    // its color times its intensity, times what the probes see of it). The fog of the probes (ProbeFogTextureUnit) is read
    // only by the compute shader of the fog volume.
    inline constexpr std::uint32_t ProbeRedTextureUnit = 6;
    inline constexpr std::uint32_t ProbeGreenTextureUnit = 7;
    inline constexpr std::uint32_t ProbeBlueTextureUnit = 8;
    inline constexpr std::uint32_t ProbeSunTextureUnit = 9;
    inline constexpr std::uint32_t ProbeFogTextureUnit = 10;
    inline constexpr std::uint32_t HasProbesUniform = 23;
    inline constexpr std::uint32_t ViewToWorldUniform = 24;
    inline constexpr std::uint32_t ProbeCornerUniform = 25;
    inline constexpr std::uint32_t ProbeScaleUniform = 26;
    // The coarse grid of the probes and the sizes of both (see Renderer::LightProbeVolume, FindProbes in Lit.frag).
    inline constexpr std::uint32_t ProbeCoarseCornerUniform = 62;
    inline constexpr std::uint32_t ProbeCoarseScaleUniform = 63;
    inline constexpr std::uint32_t ProbeFineSizeUniform = 64;
    inline constexpr std::uint32_t ProbeCoarseSizeUniform = 65;
    inline constexpr std::uint32_t ProbeSunColorUniform = 27;

    // The fog volume of the frame (see Renderer::FogVolume): the box of the light of the fog in front of every pixel, the
    // depths where its first and last slices end (vec2) and 1 / the size of the scene in pixels (vec2), to find the
    // column of a pixel, and whether there is one this frame (bool; the level has probes). Sprite.frag reads it too.
    inline constexpr std::uint32_t FogVolumeTextureUnit = 11;
    inline constexpr std::uint32_t FogVolumeDepthsUniform = 28;
    inline constexpr std::uint32_t InverseScreenSizeUniform = 29;
    inline constexpr std::uint32_t HasFogVolumeUniform = 30;

    // How many lights at the start of the light buffer are not static (int, see LightBuffer::Upload): a face of the level
    // with a lightmap is lit only by those, the rest are baked into it.
    inline constexpr std::uint32_t DynamicLightCountUniform = 31;

    // The flicker of the fires (see FireBuffer): how much the light of every fire differs this frame from the light it was
    // baked at, a shader storage buffer of vec4, layout(std430, binding = 2) readonly buffer, and how many fires it holds
    // (int). The light of each of the four fires of a face, as a white fire of intensity 1: the lightmap of the fires (see
    // GLTexture::CreateFireLightmap), read at the same place as the lightmap.
    inline constexpr std::uint32_t FiresStorageBinding = 2;
    inline constexpr std::uint32_t FireCountUniform = 32;

    // The wind of the grass (see MeshRenderer::windSway): how far it sways the top of a mesh (float, meters, 0 for every
    // mesh but the grass), and the seconds it has blown (float), which move its waves.
    inline constexpr std::uint32_t WindSwayUniform = 33;
    inline constexpr std::uint32_t WindTimeUniform = 34;
    // For a model that sways (a bush, see ModelRenderer::windSway): the height of its foot in the world and its height
    // (vec2, meters). Its top sways most, its foot not at all. A height of 0: the mesh is grass, its tips at the top of
    // its texture (v = 1).
    inline constexpr std::uint32_t WindHeightsUniform = 70;
    // The variant MOTION of ShadowDepth.vert (the depth prepass, see ObjectMotion): the frame before's placement of the
    // mesh (mat4), camera without its jitter (mat4) and time of the wind (float).
    inline constexpr std::uint32_t PreviousModelUniform = 76;
    inline constexpr std::uint32_t PreviousViewProjectionUniform = 77;
    inline constexpr std::uint32_t PreviousWindTimeUniform = 78;
    inline constexpr std::uint32_t NormalScaleUniform = 71;
    inline constexpr std::uint32_t SpecularFactorUniform = 72;

    // Stained glass (see Material::transmission): how much of the light behind the surface comes through (float, 0 for
    // everything opaque).
    inline constexpr std::uint32_t TransmissionUniform = 35;

    // The shadow map of the light that throws shadows this frame (see Renderer::ShadowMap; the light buffer marks the light,
    // see ShaderLight::innerCosine), read as a sampler2DShadow; the matrix from the coordinates of the camera into its
    // texture (mat4) and how far apart the reads of its soft edge are (float, texels).
    inline constexpr std::uint32_t ShadowMapTextureUnit = 13;
    inline constexpr std::uint32_t ViewToShadowUniform = 36;
    inline constexpr std::uint32_t ShadowSoftnessUniform = 37;

    // The shadow map of the sun, which holds only the models that move (see Renderer::ShadowCasters::MovingModels): read
    // as a sampler2DShadow; whether there is one this frame (bool) and the matrix from the coordinates of the camera into
    // its texture (mat4).
    inline constexpr std::uint32_t SunShadowMapTextureUnit = 14;
    inline constexpr std::uint32_t HasSunShadowUniform = 38;
    inline constexpr std::uint32_t ViewToSunShadowUniform = 39;

    // The shadow of the sun of the whole level (see Renderer::LevelSunShadow), read by the compute shader of the fog volume
    // and by Lit.frag for the sun on the models (whether there is one, bool; the matrix from the coordinates of the camera
    // into its texture, mat4): the depth of the level (a sampler2DShadow), the color the stained glass lets through (a sampler2D) and the
    // depth of the glass (a sampler2DShadow).
    inline constexpr std::uint32_t LevelSunDepthTextureUnit = 15;
    inline constexpr std::uint32_t LevelGlassColorTextureUnit = 16;
    inline constexpr std::uint32_t LevelGlassDepthTextureUnit = 17;
    inline constexpr std::uint32_t HasLevelSunShadowUniform = 73;
    inline constexpr std::uint32_t ViewToLevelSunUniform = 74;

    // Lit.frag: how much brighter the light of the probes is (see SceneLighting::ambientScale).
    inline constexpr std::uint32_t AmbientScaleUniform = 75;
    // Lit.frag: how many mipmap levels finer its maps are read (float, see SceneLighting::mipBias). Above the uniforms of
    // the previous frame of ShadowDepth.vert (76..78), which Lit has none of.
    inline constexpr std::uint32_t MipBiasUniform = 79;
    inline constexpr std::uint32_t FireLightmapTextureUnit = 12;

    // The ambient occlusion of the frame (see Renderer::AmbientOcclusion): a texture over the scene, r how open every pixel
    // is (0..1), g its depth in front of the eyes (meters), to blend only the texels of the same surface when it is smaller
    // than the scene; whether there is one (bool) and how deep it darkens the light from everywhere (float, the power of the
    // openness).
    inline constexpr std::uint32_t AmbientOcclusionTextureUnit = 18;
    inline constexpr std::uint32_t HasAmbientOcclusionUniform = 40;
    inline constexpr std::uint32_t AmbientOcclusionStrengthUniform = 41;

    // The shadow the weapon in the hands throws on the hands and itself (see Renderer/WeaponShadow.h): its map
    // (sampler2DShadow), which light it is the shadow of (int: -1 the sun, the place in the light buffer of a lamp, -2 none:
    // everything but the weapon) and the matrix from the coordinates of the camera into the map (mat4, -1..1).
    inline constexpr std::uint32_t WeaponShadowMapTextureUnit = 19;
    inline constexpr std::uint32_t WeaponShadowLightUniform = 60;
    inline constexpr std::uint32_t ViewToWeaponShadowUniform = 61;

    // The reflection probes of the level (see Renderer::ReflectionProbes): their cube maps (samplerCubeArray), where they
    // are and their boxes (layout(std430, binding = 5) readonly buffer ReflectionProbes) and how many there are (int; 0
    // until they are captured, or with the reflections off: then a metal reflects the light around it as before).
    inline constexpr std::uint32_t ReflectionProbesTextureUnit = 20;
    inline constexpr std::uint32_t ReflectionProbesStorageBinding = 5;
    inline constexpr std::uint32_t ReflectionProbeCountUniform = 66;

    // The plane that cuts the world for the reflection in the water (vec4 of the world: a point p is kept where
    // dot(plane, vec4(p, 1)) >= 0; see Renderer::PlanarReflection). Read only while GL_CLIP_DISTANCE0 is on.
    inline constexpr std::uint32_t ClipPlaneUniform = 67;

    // The screen-space reflections (see Renderer::ScreenReflections): whether they are on this pass (bool), the depth of the
    // frame at half its size (a sampler2D, 0..1 as the projection gives it), the picture of the last frame at half its size
    // (sampler2D), and the matrix from the coordinates of the camera into the clip space of the last frame (mat4).
    inline constexpr std::uint32_t HasScreenReflectionsUniform = 68;
    inline constexpr std::uint32_t ScreenReflectionDepthTextureUnit = 21;
    inline constexpr std::uint32_t ScreenReflectionHistoryTextureUnit = 22;
    inline constexpr std::uint32_t ViewToHistoryUniform = 69;

    // The creatures mirrored in the puddles (see Renderer::PuddleMirror): their picture (a sampler2D of the size of the scene,
    // its colors multiplied by its alpha, which is 1 where a creature is), how many there are (int) and a sphere around
    // each (vec4[16] from location 81 to 96: the middle in the coordinates of the camera, the radius).
    inline constexpr std::uint32_t CreatureReflectionTextureUnit = 23;
    inline constexpr std::uint32_t MirroredCreatureCountUniform = 80;
    inline constexpr std::uint32_t MirroredCreaturesUniform = 81;
    inline constexpr std::size_t MaximumMirroredCreatures = 16;

    // Parts of Lit.frag skipped (int, the bits of Renderer::LitShaderPart), for the render sweep; 0 in the game.
    inline constexpr std::uint32_t SkippedPartsUniform = 42;

    // The lights a model goes through (see GatherLampsReaching): how many (int; -1 without such a list, then the shader
    // goes through all lights or the dynamic ones, as before), and their places in the light buffer (int[16], from
    // location 44 to 59).
    inline constexpr std::uint32_t LampListCountUniform = 43;
    inline constexpr std::uint32_t LampListUniform = 44;

    // --- Every shader that places vertices in the world (all mesh shaders and DebugLines) ---

    // Uniforms: layout(location = N) uniform mat4 ... . DebugLines has no model matrix: its lines are in world coordinates
    // already, so it starts at the view matrix.
    inline constexpr std::uint32_t ModelUniform = 0;
    inline constexpr std::uint32_t ViewUniform = 1;
    inline constexpr std::uint32_t ProjectionUniform = 2;

    // --- DebugLines (see DebugLineRenderer) ---

    // Vertex inputs: both ends of the line, its color and which corner of the strip the vertex is.
    inline constexpr std::uint32_t DebugLineStartAttribute = 0;
    inline constexpr std::uint32_t DebugLineEndAttribute = 1;
    inline constexpr std::uint32_t DebugLineColorAttribute = 2;
    inline constexpr std::uint32_t DebugLineCornerAttribute = 3;

    // Uniforms after the view and projection matrices: the size of the frame and the width of the lines, in pixels.
    inline constexpr std::uint32_t DebugLineViewportSizeUniform = 3;
    inline constexpr std::uint32_t DebugLineWidthUniform = 4;

    // --- Sky (see DrawSky) ---

    // Vertex input: the position only (MeshPositionAttribute). Uniforms after the model, view and projection matrices: where
    // the eyes are, in the world (vec3), so every pixel knows the direction it is seen in.
    inline constexpr std::uint32_t SkyCameraPositionUniform = 3;

    // The clouds of the sky (see Renderer::Clouds): whether they are made yet (bool), and their map (a sampler2D).
    inline constexpr std::uint32_t SkyHasCloudsUniform = 4;
    inline constexpr std::uint32_t SkyCloudMapTextureUnit = 0;

    // The sun shown on the sky: the direction towards it in the world (vec3) and its light (vec3, color times intensity).
    inline constexpr std::uint32_t SkySunDirectionUniform = 5;
    inline constexpr std::uint32_t SkySunColorUniform = 6;

    // The haze of the horizon (vec3, linear): the color of the fog of the level; and the color of the top of the sky
    // (vec3, linear, see Renderer::SkyTopColor).
    inline constexpr std::uint32_t SkyHorizonColorUniform = 7;
    inline constexpr std::uint32_t SkyTopColorUniform = 8;

    // --- Water (see WaterRenderer and Water.frag) ---

    // The view and projection matrices are at ViewUniform - 1 and ProjectionUniform - 1 (0 and 1: no model matrix, the
    // vertices are in the world). The ripples and the murk, the copies of the scene under the water.
    inline constexpr std::uint32_t WaterViewUniform = 0;
    inline constexpr std::uint32_t WaterProjectionUniform = 1;
    inline constexpr std::uint32_t WaterNormalsTextureUnit = 0;
    inline constexpr std::uint32_t WaterColorTextureUnit = 1;
    inline constexpr std::uint32_t WaterSceneColorTextureUnit = 2;
    inline constexpr std::uint32_t WaterSceneDepthTextureUnit = 3;
    inline constexpr std::uint32_t WaterTimeUniform = 2;
    inline constexpr std::uint32_t WaterInverseProjectionUniform = 3;
    inline constexpr std::uint32_t WaterInverseScreenSizeUniform = 4;
    inline constexpr std::uint32_t WaterSunDirectionUniform = 5;
    inline constexpr std::uint32_t WaterSunColorUniform = 6;
    // The fog as in Lit.frag (the fog volume at FogVolumeTextureUnit), and the light probes (at their units of Lit).
    inline constexpr std::uint32_t WaterFogColorUniform = 7;
    inline constexpr std::uint32_t WaterFogDensityUniform = 8;
    inline constexpr std::uint32_t WaterFogHeightFalloffUniform = 9;
    inline constexpr std::uint32_t WaterFogBaseHeightUniform = 10;
    inline constexpr std::uint32_t WaterCameraHeightUniform = 11;
    inline constexpr std::uint32_t WaterHasFogVolumeUniform = 12;
    inline constexpr std::uint32_t WaterFogVolumeDepthsUniform = 13;
    inline constexpr std::uint32_t WaterHasProbesUniform = 14;
    inline constexpr std::uint32_t WaterProbeCornerUniform = 15;
    inline constexpr std::uint32_t WaterProbeScaleUniform = 16;
    inline constexpr std::uint32_t WaterProbeSunColorUniform = 17;
    inline constexpr std::uint32_t WaterProbeCoarseCornerUniform = 18;
    inline constexpr std::uint32_t WaterProbeCoarseScaleUniform = 19;
    inline constexpr std::uint32_t WaterProbeFineSizeUniform = 20;
    inline constexpr std::uint32_t WaterProbeCoarseSizeUniform = 21;
    // The reflection probes (at ReflectionProbesTextureUnit and ReflectionProbesStorageBinding), and the eyes in the world.
    inline constexpr std::uint32_t WaterReflectionProbeCountUniform = 22;
    inline constexpr std::uint32_t WaterCameraPositionUniform = 23;
    // The distances to the shores (see WaterSurface): the texture, and where it lies seen from above (vec2 corner, vec2 size).
    inline constexpr std::uint32_t WaterShoreTextureUnit = 4;
    inline constexpr std::uint32_t WaterShoreCornerUniform = 25;
    inline constexpr std::uint32_t WaterShoreSizeUniform = 26;
    // The world mirrored in the water (see PlanarReflection), and whether it was drawn this frame (bool).
    inline constexpr std::uint32_t WaterPlanarReflectionTextureUnit = 5;
    inline constexpr std::uint32_t WaterHasPlanarReflectionUniform = 27;
    // How much of the sky the piers and bridges cover (see WaterSurface::cover), on the grid of the distances to the shores.
    inline constexpr std::uint32_t WaterCoverTextureUnit = 10;
    // The shadow of the sun of the level (its depth map at LevelSunDepthTextureUnit): whether it is drawn (bool), and the
    // matrix from the world into it (mat4).
    inline constexpr std::uint32_t WaterHasLevelSunShadowUniform = 28;
    inline constexpr std::uint32_t WaterWorldToLevelSunUniform = 29;

    // --- Sprite (see SpriteRenderer) ---

    // Vertex inputs: the corner in world coordinates (no model matrix, like DebugLines), its texture coordinates and the
    // color that tints the texture. The texture is uniAlbedoTexture (AlbedoTextureUnit).
    inline constexpr std::uint32_t SpritePositionAttribute = 0;
    inline constexpr std::uint32_t SpriteTexCoordAttribute = 1;
    inline constexpr std::uint32_t SpriteColorAttribute = 2;

    // Uniforms after the view and projection matrices: the fog (vec3 color, float density, float height falloff, float base
    // height), the height of the eyes in the world (float), and whether the sprites drawn now are additive (bool).
    inline constexpr std::uint32_t SpriteFogColorUniform = 3;
    inline constexpr std::uint32_t SpriteFogDensityUniform = 4;
    inline constexpr std::uint32_t SpriteFogHeightFalloffUniform = 5;
    inline constexpr std::uint32_t SpriteFogBaseHeightUniform = 6;
    inline constexpr std::uint32_t SpriteCameraHeightUniform = 7;
    inline constexpr std::uint32_t SpriteIsAdditiveUniform = 8;

    // The fog volume, so the fog in front of a sprite is lit like the fog in front of the world (FogVolumeTextureUnit):
    // whether there is one this frame (bool), 1 / the size of the scene in pixels (vec2), the depths of the first and last
    // slices (vec2).
    inline constexpr std::uint32_t SpriteHasFogVolumeUniform = 9;
    inline constexpr std::uint32_t SpriteInverseScreenSizeUniform = 10;
    inline constexpr std::uint32_t SpriteFogVolumeDepthsUniform = 11;

    // The light probes, which light the sprites that cover (ProbeRedTextureUnit and the next ones): whether there are
    // any (bool), where the box of their textures begins and 1 / its size (vec3), the light of the sun (vec3).
    inline constexpr std::uint32_t SpriteHasProbesUniform = 12;
    inline constexpr std::uint32_t SpriteProbeCornerUniform = 13;
    inline constexpr std::uint32_t SpriteProbeScaleUniform = 14;
    inline constexpr std::uint32_t SpriteProbeSunColorUniform = 15;
    inline constexpr std::uint32_t SpriteProbeCoarseCornerUniform = 16;
    inline constexpr std::uint32_t SpriteProbeCoarseScaleUniform = 17;
    inline constexpr std::uint32_t SpriteProbeFineSizeUniform = 18;
    inline constexpr std::uint32_t SpriteProbeCoarseSizeUniform = 19;

    // The exposure the sprites are divided by, so they look the same on the screen however the frame is exposed (see
    // Renderer::ScreenExposure): the multiplier of the stops of the Renderer window (float, 0: nothing divided), and
    // whether the exposure of eye adaptation is divided too (bool, read from EyeAdaptationStateStorageBinding).
    inline constexpr std::uint32_t SpriteExposureToCancelUniform = 20;
    inline constexpr std::uint32_t SpriteCancelsEyeAdaptationUniform = 21;

    // The variant SOLID: where the corner was the frame before (vec3, in the world), and the camera of that frame without
    // its jitter (mat4). The shader writes the motion into the second output (see SceneFramebuffer::BeginObjectMotion).
    inline constexpr std::uint32_t SpritePreviousPositionAttribute = 3;
    inline constexpr std::uint32_t SpritePreviousViewProjectionUniform = 22;

    // --- FogWisp (see FogWispRenderer) ---

    // The wisps (a FogWispVolume each), the noise they are made of and the depth of the scene (sampler2D, see
    // SceneDepthCopy). Also reads the fog volume at FogVolumeTextureUnit.
    inline constexpr std::uint32_t FogWispsStorageBinding = 7;
    inline constexpr std::uint32_t FogWispNoiseTextureUnit = 0;
    inline constexpr std::uint32_t FogWispSceneDepthTextureUnit = 1;

    // Uniforms besides the view and the projection: the color of the fog of the map (vec3), the eyes in the world (vec3),
    // whether there is a fog volume (bool), 1 / the size of the scene in pixels (vec2), the depths of the first and last
    // slices of the volume (vec2), the seconds the wind has blown (float), how much brighter than the fog they are (float).
    inline constexpr std::uint32_t FogWispColorUniform = 3;
    inline constexpr std::uint32_t FogWispCameraPositionUniform = 4;
    inline constexpr std::uint32_t FogWispHasFogVolumeUniform = 5;
    inline constexpr std::uint32_t FogWispInverseScreenSizeUniform = 6;
    inline constexpr std::uint32_t FogWispFogVolumeDepthsUniform = 7;
    inline constexpr std::uint32_t FogWispWindTimeUniform = 8;
    inline constexpr std::uint32_t FogWispBrightnessUniform = 9;

    // --- ModelOutline (see DrawModelOutlines) ---

    // Uniforms besides the model, the view and the projection: how far the copy is moved on the screen (vec2, the screen
    // is 2 wide), how deep it lies (float, meters), its color (vec3, linear), and the exposure to divide by, as for the
    // sprites (float, bool; read from EyeAdaptationStateStorageBinding).
    inline constexpr std::uint32_t ModelOutlineShiftUniform = 3;
    inline constexpr std::uint32_t ModelOutlineDepthUniform = 4;
    inline constexpr std::uint32_t ModelOutlineColorUniform = 5;
    inline constexpr std::uint32_t ModelOutlineExposureToCancelUniform = 6;
    inline constexpr std::uint32_t ModelOutlineCancelsEyeAdaptationUniform = 7;

    // --- GameUI (see RmlUiRendererBackend) ---

    // Vertex inputs: the corner in window pixels, its color (4 bytes, alpha premultiplied) and texture coordinates.
    inline constexpr std::uint32_t GameUIPositionAttribute = 0;
    inline constexpr std::uint32_t GameUIColorAttribute = 1;
    inline constexpr std::uint32_t GameUITexCoordAttribute = 2;

    // Uniforms besides the projection (ProjectionUniform): how far the geometry is moved, in pixels. The texture is
    // uniAlbedoTexture (AlbedoTextureUnit).
    inline constexpr std::uint32_t GameUITranslationUniform = 3;

    // The transform of the element (a rotation of a hit marker line, CSS "transform"), applied after the translation.
    inline constexpr std::uint32_t GameUITransformUniform = 4;

    // --- Present (see SceneFramebuffer) ---

    // The texture unit of the HDR picture of the scene: layout(binding = 0) uniform sampler2D uniSceneColor. No vertex
    // inputs: the corners of the triangle over the screen come from gl_VertexID.
    inline constexpr std::uint32_t SceneColorTextureUnit = 0;

    // Uniforms: the exposure as a multiplier (float) and the tone mapping (int, the value of Renderer::ToneMapping).
    inline constexpr std::uint32_t PresentExposureUniform = 0;
    inline constexpr std::uint32_t PresentToneMappingUniform = 1;

    // 1 / the size of the screen in pixels (vec2): where a pixel of the screen lies on the scene, which may be smaller (see
    // RenderSettings::renderScale).
    inline constexpr std::uint32_t PresentInverseScreenSizeUniform = 2;

    // Whether the exposure of eye adaptation is added (bool); it is read from EyeAdaptationStateStorageBinding.
    inline constexpr std::uint32_t PresentUsesEyeAdaptationUniform = 3;

    // The bloom (see Renderer::Bloom): the first level of its chain (sampler2D) and how much of it is mixed into the scene
    // (float, 0 without bloom).
    inline constexpr std::uint32_t PresentBloomTextureUnit = 1;
    inline constexpr std::uint32_t PresentBloomStrengthUniform = 4;

    // The color grade (see Renderer::ColorGrade): its color table (sampler3D) and whether there is one (bool).
    inline constexpr std::uint32_t PresentColorGradeTextureUnit = 2;
    inline constexpr std::uint32_t PresentHasColorGradeUniform = 5;

    // The look of film (see RenderSettings::film): how much darker the corners are and how strong the grain is (float, 0
    // none), and the number of the frame (int), which the grain changes with.
    inline constexpr std::uint32_t PresentVignetteStrengthUniform = 6;
    inline constexpr std::uint32_t PresentGrainStrengthUniform = 7;
    inline constexpr std::uint32_t PresentFrameUniform = 8;

    // How far apart red and blue are moved at the corners (float, of the size of the screen; 0 none).
    inline constexpr std::uint32_t PresentChromaticAberrationUniform = 9;

    // Whether FXAA follows (bool): then the brightness of the picture goes into alpha, and the grain is left to FXAA.
    inline constexpr std::uint32_t PresentIsForFxaaUniform = 10;
    // The screen blurred behind the weapon wheel (float, 0..1), the level of the chain of bloom it is read from (float), and
    // what that level is multiplied by (float, see Bloom::GetLevelCount).
    inline constexpr std::uint32_t PresentScreenBlurUniform = 11;
    inline constexpr std::uint32_t PresentBlurLevelUniform = 12;
    inline constexpr std::uint32_t PresentBlurScaleUniform = 13;
    // How strongly the scene is sharpened as it is read (float, 0 not at all; after temporal anti-aliasing).
    inline constexpr std::uint32_t PresentSharpnessUniform = 14;

    // --- Fxaa (see SceneFramebuffer and RenderSettings::antiAliasing) ---

    // The picture Present wrote (sampler2D, rgb sRGB numbers, a the brightness), and the uniforms: 1 / its size in pixels
    // (vec2), the strength of the film grain (float) and the number of the frame (int).
    inline constexpr std::uint32_t FxaaPictureTextureUnit = 0;
    inline constexpr std::uint32_t FxaaInverseSizeUniform = 0;
    inline constexpr std::uint32_t FxaaGrainStrengthUniform = 1;
    inline constexpr std::uint32_t FxaaFrameUniform = 2;

    // --- FsrUpscale and FsrSharpen (see SceneFramebuffer and RenderSettings::upscaling) ---

    // FsrUpscale reads the picture (sampler2D) with the size of the picture / the size of the screen (vec2).
    inline constexpr std::uint32_t FsrUpscalePictureTextureUnit = 0;
    inline constexpr std::uint32_t FsrUpscaleScaleUniform = 0;

    // FsrSharpen reads the stretched picture (sampler2D), or the smaller one it stretches itself (Upscaling::Sharpened),
    // with how sharp (float, 1 the most), the strength of the film grain (float), the number of the frame (int) and 1 / the
    // size of the screen (vec2).
    inline constexpr std::uint32_t FsrSharpenPictureTextureUnit = 0;
    inline constexpr std::uint32_t FsrSharpenSharpnessUniform = 0;
    inline constexpr std::uint32_t FsrSharpenGrainStrengthUniform = 1;
    inline constexpr std::uint32_t FsrSharpenFrameUniform = 2;
    inline constexpr std::uint32_t FsrSharpenInverseScreenSizeUniform = 3;

    // --- BloomDownsample.comp and BloomUpsample.comp (see Renderer::Bloom) ---

    // Both read a picture at BloomSourceTextureUnit (sampler2D: the scene, or the chain of bloom at a level) and write a
    // level of the chain at BloomTargetImageUnit (layout(binding = 0, r11f_g11f_b10f) image2D).
    inline constexpr std::uint32_t BloomSourceTextureUnit = 0;
    inline constexpr std::uint32_t BloomTargetImageUnit = 0;

    // Uniforms: the level read (int), 1 / its size in texels (vec2), and, the first only, whether it reads the scene
    // (bool).
    inline constexpr std::uint32_t BloomSourceLevelUniform = 0;
    inline constexpr std::uint32_t BloomInverseSourceSizeUniform = 1;
    inline constexpr std::uint32_t BloomIsFirstUniform = 2;

    // --- MotionBlur.comp (see Renderer::MotionBlur) ---

    // It reads the scene and its depth (sampler2D each) and writes the blurred scene (layout(binding = 0, rgba16f)
    // image2D). Uniforms: from a point of this frame to the screen of the last one (mat4), how much of the motion is
    // smeared (float) and the longest smear in pixels (float).
    inline constexpr std::uint32_t MotionBlurSceneTextureUnit = 0;
    inline constexpr std::uint32_t MotionBlurDepthTextureUnit = 1;
    inline constexpr std::uint32_t MotionBlurTargetImageUnit = 0;
    inline constexpr std::uint32_t MotionBlurCurrentToPreviousUniform = 0;
    inline constexpr std::uint32_t MotionBlurStrengthUniform = 1;
    inline constexpr std::uint32_t MotionBlurMaxLengthUniform = 2;

    // --- TemporalAntiAliasing.comp (see Renderer::TemporalAntiAliasing) ---

    // It reads the scene, its depth, the history and the motion (sampler2D each) and writes the result (layout(binding
    // = 0, rgba16f) image2D) or the motion (layout(binding = 1, rg16f) image2D). Uniforms: the step (int: 0 the motion,
    // 1 the resolve), from a point of this frame to the screen of the last one (mat4), whether there is a history (bool)
    // and whether the weapon was drawn over the world (bool).
    inline constexpr std::uint32_t TemporalAntiAliasingSceneTextureUnit = 0;
    inline constexpr std::uint32_t TemporalAntiAliasingDepthTextureUnit = 1;
    inline constexpr std::uint32_t TemporalAntiAliasingHistoryTextureUnit = 2;
    inline constexpr std::uint32_t TemporalAntiAliasingMotionTextureUnit = 3;
    inline constexpr std::uint32_t TemporalAntiAliasingObjectMotionTextureUnit = 4;
    inline constexpr std::uint32_t TemporalAntiAliasingTargetImageUnit = 0;
    inline constexpr std::uint32_t TemporalAntiAliasingMotionImageUnit = 1;
    // The depth of the world kept for FSR 3 (r32f), and the two numbers of the projections of the weapon and of the world
    // (vec2 each: [2][2] and [3][2] of the matrix) that move a depth of the weapon into the depths of the world.
    inline constexpr std::uint32_t TemporalAntiAliasingDepthImageUnit = 2;
    inline constexpr std::uint32_t TemporalAntiAliasingWeaponDepthFactorsUniform = 5;
    inline constexpr std::uint32_t TemporalAntiAliasingWorldDepthFactorsUniform = 6;
    inline constexpr std::uint32_t TemporalAntiAliasingStageUniform = 0;
    inline constexpr std::uint32_t TemporalAntiAliasingCurrentToPreviousUniform = 1;
    inline constexpr std::uint32_t TemporalAntiAliasingHasHistoryUniform = 2;
    inline constexpr std::uint32_t TemporalAntiAliasingHasWeaponLayerUniform = 3;
    inline constexpr std::uint32_t TemporalAntiAliasingHasObjectMotionUniform = 4;

    // --- FogVolume.comp (see Renderer::FogVolume) ---

    // The box it fills: layout(binding = 0, rgba16f) uniform writeonly image3D. It reads the fog of the probes at
    // ProbeFogTextureUnit, how much of the sun they see at ProbeSunTextureUnit and the shadow of the sun of the level at
    // LevelSunDepthTextureUnit and the two after it.
    inline constexpr std::uint32_t FogVolumeImageUnit = 0;

    // Uniforms: the box of the probes (vec3 corner, vec3 scale), the inverse of the projection and of the view (mat4), the
    // fog (float density, height falloff, base height) and the depths of the first and last slices (float).
    inline constexpr std::uint32_t FogVolumeProbeCornerUniform = 0;
    inline constexpr std::uint32_t FogVolumeProbeScaleUniform = 1;
    inline constexpr std::uint32_t FogVolumeProbeCoarseCornerUniform = 18;
    inline constexpr std::uint32_t FogVolumeProbeCoarseScaleUniform = 19;
    inline constexpr std::uint32_t FogVolumeProbeFineSizeUniform = 20;
    inline constexpr std::uint32_t FogVolumeProbeCoarseSizeUniform = 21;
    inline constexpr std::uint32_t FogVolumeInverseProjectionUniform = 2;
    inline constexpr std::uint32_t FogVolumeViewToWorldUniform = 3;
    inline constexpr std::uint32_t FogVolumeDensityUniform = 4;
    inline constexpr std::uint32_t FogVolumeHeightFalloffUniform = 5;
    inline constexpr std::uint32_t FogVolumeBaseHeightUniform = 6;
    inline constexpr std::uint32_t FogVolumeNearDepthUniform = 7;
    inline constexpr std::uint32_t FogVolumeFarDepthUniform = 8;

    // The sun in the fog: whether there is a shadow of the sun of the level (bool; without it the probes say how much of the
    // sun a point sees, ProbeSunTextureUnit), the matrix from the world into its texture (mat4), the way to the sun (vec3,
    // length 1), the light of the sun in the fog (vec3, LightProbeVolume::fogSunLight) and how much more of it the fog
    // sends on forwards than back (float, the g of the Henyey-Greenstein phase function, 0 the same every way) and how
    // sharply its beams stand out (float, 0..1, see ShadowSettings::lightShaftStrength).
    inline constexpr std::uint32_t FogVolumeHasLevelSunShadowUniform = 9;
    inline constexpr std::uint32_t FogVolumeWorldToLevelSunUniform = 10;
    inline constexpr std::uint32_t FogVolumeTowardsSunUniform = 11;
    inline constexpr std::uint32_t FogVolumeSunLightUniform = 12;
    inline constexpr std::uint32_t FogVolumeForwardScatteringUniform = 13;
    inline constexpr std::uint32_t FogVolumeShaftStrengthUniform = 14;

    // The light of the slices of the frames before (see FogVolume::HistoryWeight): the light of every slice of this frame
    // goes to an image (FogVolumeHistoryImageUnit, rgba16f image3D), the last frame's is read from a texture
    // (FogVolumeHistoryTextureUnit, sampler3D). Uniforms: the matrix from the world to the screen of the last frame (mat4),
    // how far the points of this frame are moved (vec3: x and y across the cell in cells, z along the slice, 0..1) and how
    // much of the last frames is kept (float, 0 when there are none yet).
    inline constexpr std::uint32_t FogVolumeHistoryImageUnit = 1;
    inline constexpr std::uint32_t FogVolumeHistoryTextureUnit = 0;
    inline constexpr std::uint32_t FogVolumePreviousWorldToScreenUniform = 15;
    inline constexpr std::uint32_t FogVolumeJitterUniform = 16;
    inline constexpr std::uint32_t FogVolumeHistoryWeightUniform = 17;

    // --- Clouds.comp (see Renderer::Clouds) ---

    // The map of the clouds it updates: layout(binding = 0, rgba16f) uniform image2D, read and written. The noise the
    // clouds are cut from: the shape at CloudShapeTextureUnit, the detail at CloudDetailTextureUnit, the weather map at
    // CloudWeatherTextureUnit (sampler3D, tiled).
    inline constexpr std::uint32_t CloudMapImageUnit = 0;
    inline constexpr std::uint32_t CloudShapeTextureUnit = 0;
    inline constexpr std::uint32_t CloudDetailTextureUnit = 1;
    inline constexpr std::uint32_t CloudWeatherTextureUnit = 2;

    // Uniforms: how far the wind has carried the clouds (vec3, meters, see Clouds::Update), towards the sun (vec3,
    // length 1) and its light (vec3, color times intensity), the colors of the horizon and of the top of the sky (vec3,
    // linear), which texel of every block of texels is computed this frame and the size of the block (int, see
    // Clouds::Update), how much of the old value of a texel is kept and where along its first step the walk begins
    // (float), and the first column of the map computed this frame (int: 0 or half the width, see Clouds::Update).
    inline constexpr std::uint32_t CloudsWindOffsetUniform = 0;
    inline constexpr std::uint32_t CloudsTowardsSunUniform = 1;
    inline constexpr std::uint32_t CloudsSunLightUniform = 2;
    inline constexpr std::uint32_t CloudsHorizonColorUniform = 3;
    inline constexpr std::uint32_t CloudsTopColorUniform = 4;
    inline constexpr std::uint32_t CloudsBlockTexelUniform = 5;
    inline constexpr std::uint32_t CloudsBlockSizeUniform = 6;
    inline constexpr std::uint32_t CloudsHistoryWeightUniform = 7;
    inline constexpr std::uint32_t CloudsJitterUniform = 8;
    inline constexpr std::uint32_t CloudsFirstColumnUniform = 9;

    // The quality of the clouds (see CloudSettings): how many of the steps of the walk through the layer are taken
    // (float, 0.5..1) and how many towards the sun (int).
    inline constexpr std::uint32_t CloudsViewStepScaleUniform = 10;
    inline constexpr std::uint32_t CloudsSunStepsUniform = 11;

    // How far the small forms at the edges have drifted against the large ones (vec3, meters), and the look of the clouds
    // (float each, see CloudSettings): the coverage, the density, the bottom and the top of the layer (meters).
    inline constexpr std::uint32_t CloudsDetailOffsetUniform = 13;
    inline constexpr std::uint32_t CloudsCoverageUniform = 14;
    inline constexpr std::uint32_t CloudsDensityUniform = 15;
    inline constexpr std::uint32_t CloudsBottomUniform = 16;
    inline constexpr std::uint32_t CloudsTopUniform = 17;

    // --- AmbientOcclusion.comp and AmbientOcclusionBlur.comp (see Renderer::AmbientOcclusion) ---

    // The first reads the depth of the scene (a sampler2D at AmbientOcclusionDepthTextureUnit) and writes how open every
    // pixel is and its depth in front of the eyes into layout(binding = 0, rg16f) uniform writeonly image2D; the second
    // reads that (a sampler2D at AmbientOcclusionNoisyTextureUnit) and writes it blurred into the same kind of image.
    inline constexpr std::uint32_t AmbientOcclusionImageUnit = 0;
    inline constexpr std::uint32_t AmbientOcclusionDepthTextureUnit = 0;
    inline constexpr std::uint32_t AmbientOcclusionNoisyTextureUnit = 1;

    // Uniforms of AmbientOcclusion.comp: four numbers of the projection (vec4: p00, p11, p22, p32, from the depth back into
    // the coordinates of the camera), pixels per meter at 1 m in front of the eyes (float), the radius (float, meters),
    // the directions and the steps along each (int).
    inline constexpr std::uint32_t OcclusionProjectionUniform = 0;
    inline constexpr std::uint32_t OcclusionPixelsPerMeterUniform = 1;
    inline constexpr std::uint32_t OcclusionRadiusUniform = 2;
    inline constexpr std::uint32_t OcclusionDirectionCountUniform = 3;
    inline constexpr std::uint32_t OcclusionStepCountUniform = 4;

    // --- ReflectionFilter.comp (see Renderer::ReflectionProbes) ---

    // It reads the cube map a probe saw (samplerCube) and writes one level of the array of cube maps
    // (layout(binding = 0, rgba16f) uniform writeonly imageCubeArray). Uniforms: the layer of the probe (int), the
    // roughness of the level (float, 0..1) and its side in pixels (int).
    inline constexpr std::uint32_t ReflectionFilterSourceTextureUnit = 0;
    inline constexpr std::uint32_t ReflectionFilterTargetImageUnit = 0;
    inline constexpr std::uint32_t ReflectionFilterLayerUniform = 0;
    inline constexpr std::uint32_t ReflectionFilterRoughnessUniform = 1;
    inline constexpr std::uint32_t ReflectionFilterSizeUniform = 2;

    // --- LuminanceHistogram.comp (see Renderer::EyeAdaptation) ---

    // The counts it adds to: layout(std430, binding = 3) buffer Histogram { uint uniHistogram[256]; }. It reads the scene at
    // SceneColorTextureUnit.
    inline constexpr std::uint32_t LuminanceHistogramStorageBinding = 3;

    // Uniforms (float): where the first bin starts in stops (log2 of the brightness), 1 / the stops all bins cover.
    inline constexpr std::uint32_t HistogramMinimumStopsUniform = 0;
    inline constexpr std::uint32_t HistogramInverseStopRangeUniform = 1;

    // --- EyeAdaptation.comp (see Renderer::EyeAdaptation) ---

    // The state it keeps between frames: layout(std430, binding = 4) buffer Exposure (Renderer::EyeAdaptation::State). It
    // reads the histogram at LuminanceHistogramStorageBinding.
    inline constexpr std::uint32_t EyeAdaptationStateStorageBinding = 4;

    // Uniforms: the range of the histogram (float: its first stop, the stops it covers), the shares of the darkest and the
    // brightest pixels left out, the limits of the exposure in stops, the speeds into light and into darkness, the seconds
    // since the last frame (float), whether to jump to the target (bool), the average brightness that keeps the exposure
    // at 0 and the part of the difference from it made up (float).
    inline constexpr std::uint32_t AdaptationMinimumStopsUniform = 0;
    inline constexpr std::uint32_t AdaptationStopRangeUniform = 1;
    inline constexpr std::uint32_t AdaptationDarkestIgnoredUniform = 2;
    inline constexpr std::uint32_t AdaptationBrightestIgnoredUniform = 3;
    inline constexpr std::uint32_t AdaptationMinimumExposureUniform = 4;
    inline constexpr std::uint32_t AdaptationMaximumExposureUniform = 5;
    inline constexpr std::uint32_t AdaptationSpeedToLightUniform = 6;
    inline constexpr std::uint32_t AdaptationSpeedToDarkUniform = 7;
    inline constexpr std::uint32_t AdaptationDeltaTimeUniform = 8;
    inline constexpr std::uint32_t AdaptationIsResetUniform = 9;
    inline constexpr std::uint32_t AdaptationReferenceStopsUniform = 10;
    inline constexpr std::uint32_t AdaptationStrengthUniform = 11;

    // SunShafts.comp (see Renderer::SunShafts).
    inline constexpr std::uint32_t ShaftsDepthTextureUnit = 0;
    inline constexpr std::uint32_t ShaftsInTextureUnit = 1;
    inline constexpr std::uint32_t ShaftsLevelSunDepthTextureUnit = 2;
    inline constexpr std::uint32_t ShaftsLevelGlassColorTextureUnit = 3;
    inline constexpr std::uint32_t ShaftsLevelGlassDepthTextureUnit = 4;
    inline constexpr std::uint32_t ShaftsOutImageUnit = 0;
    inline constexpr std::uint32_t ShaftsSceneImageUnit = 1;
    inline constexpr std::uint32_t ShaftsStageUniform = 0;
    inline constexpr std::uint32_t ShaftsInverseProjectionUniform = 1;
    inline constexpr std::uint32_t ShaftsViewToWorldUniform = 2;
    inline constexpr std::uint32_t ShaftsFogDensityUniform = 3;
    inline constexpr std::uint32_t ShaftsFogHeightFalloffUniform = 4;
    inline constexpr std::uint32_t ShaftsFogBaseHeightUniform = 5;
    inline constexpr std::uint32_t ShaftsFogColorUniform = 6;
    inline constexpr std::uint32_t ShaftsWorldToLevelSunUniform = 7;
    inline constexpr std::uint32_t ShaftsTowardsSunUniform = 8;
    inline constexpr std::uint32_t ShaftsSunLightUniform = 9;
    inline constexpr std::uint32_t ShaftsForwardScatteringUniform = 10;
    inline constexpr std::uint32_t ShaftsStrengthUniform = 11;
    inline constexpr std::uint32_t ShaftsReachUniform = 12;
    inline constexpr std::uint32_t ShaftsTargetSizeUniform = 13;

    // FogVolume.comp: whether SunShafts draws the beams for every pixel.
    inline constexpr std::uint32_t FogVolumePixelShaftsUniform = 22;

    // --- WeaponWheel (see WeaponWheelRenderer) ---

    // The size of the screen in pixels (vec2), the middle of the wheel on it (vec2, pixels from the top left), its outer
    // and inner radius (vec2, pixels), the size of a pixel of its pixel art (float), how far it has opened (float, 0..1).
    inline constexpr std::uint32_t WeaponWheelScreenSizeUniform = 0;
    inline constexpr std::uint32_t WeaponWheelCenterUniform = 1;
    inline constexpr std::uint32_t WeaponWheelRadiiUniform = 2;
    inline constexpr std::uint32_t WeaponWheelPixelSizeUniform = 3;
    inline constexpr std::uint32_t WeaponWheelOpennessUniform = 4;

    // The segment of the weapon in the hands (int, -1 none) and the pointer (vec2: its angle clockwise from the top in
    // radians, and 1 if it is shown).
    inline constexpr std::uint32_t WeaponWheelHeldSegmentUniform = 5;
    inline constexpr std::uint32_t WeaponWheelPointerUniform = 6;

    // Per segment (vec4[8]): what it shows (0 locked, 1 ready, 2 empty), how far it is lifted, how far it has appeared.
    inline constexpr std::uint32_t WeaponWheelSegmentsUniform = 7;

    // --- MenuTitle (see MenuTitleRenderer) ---

    // The size of the screen in pixels (vec2), the place of the picture of the title on it (vec4: x and y of its top left
    // corner, width, height, in pixels from the top left), the seconds the menu has been seen (float), the height of the
    // screen / 1080 (float), how much of the title is seen (float, 0..1), and the texture units of the picture and of its
    // soft masks.
    inline constexpr std::uint32_t MenuTitleScreenSizeUniform = 0;
    inline constexpr std::uint32_t MenuTitleRectUniform = 1;
    inline constexpr std::uint32_t MenuTitleTimeUniform = 2;
    inline constexpr std::uint32_t MenuTitleScaleUniform = 3;
    inline constexpr std::uint32_t MenuTitleOpacityUniform = 4;
    inline constexpr std::uint32_t MenuTitleTextureUnit = 0;
    inline constexpr std::uint32_t MenuTitleMasksTextureUnit = 1;

    // --- MenuFog (see MenuFogRenderer) ---

    // The size of the screen in pixels (vec2), the box of the item (vec4: x and y of its top left corner, width, height,
    // in pixels from the top left), the seconds the menu has been seen (float), the height of the screen / 1080 (float),
    // how thick the fog is (float, 0..1), and a number of the item's own (float).
    inline constexpr std::uint32_t MenuFogScreenSizeUniform = 0;
    inline constexpr std::uint32_t MenuFogRectUniform = 1;
    inline constexpr std::uint32_t MenuFogTimeUniform = 2;
    inline constexpr std::uint32_t MenuFogScaleUniform = 3;
    inline constexpr std::uint32_t MenuFogStrengthUniform = 4;
    inline constexpr std::uint32_t MenuFogSeedUniform = 5;

    // --- LoadingFill (see LoadingFillRenderer) ---

    // The size of the screen in pixels (vec2), the slot of the groove (vec4: x and y of its top left corner, width,
    // height, in pixels from the top left), the seconds the loading screen has been seen (float), how much of the slot is
    // filled (float, 0..1), and the opacity of the fill (float, 0..1).
    inline constexpr std::uint32_t LoadingFillScreenSizeUniform = 0;
    inline constexpr std::uint32_t LoadingFillRectUniform = 1;
    inline constexpr std::uint32_t LoadingFillTimeUniform = 2;
    inline constexpr std::uint32_t LoadingFillProgressUniform = 3;
    inline constexpr std::uint32_t LoadingFillOpacityUniform = 4;

    // --- PauseBackdrop (see PauseBackdrop) ---

    // What the shader does (int: 0 blurs a picture one way, 1 draws the kept frame onto the screen), 1 / the size in
    // pixels of what it draws into (vec2), the way of the blur (vec2: (1, 0) across, (0, 1) down), and how far the dark of
    // the pause menu has come (float, 0..1). The frame as it was and its blur on two texture units.
    inline constexpr std::uint32_t PauseBackdropModeUniform = 0;
    inline constexpr std::uint32_t PauseBackdropInverseSizeUniform = 1;
    inline constexpr std::uint32_t PauseBackdropDirectionUniform = 2;
    inline constexpr std::uint32_t PauseBackdropDarkeningUniform = 3;
    inline constexpr std::uint32_t PauseBackdropFrameTextureUnit = 0;
    inline constexpr std::uint32_t PauseBackdropBlurredTextureUnit = 1;
}
