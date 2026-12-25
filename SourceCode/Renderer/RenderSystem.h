#pragma once

#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/Assets/ShaderStore.h"
#include "Renderer/Camera/View.h"
#include "Renderer/Fog.h"
#include "Renderer/Light.h"
#include "Renderer/LightBuffer.h"
#include "Renderer/LightProbeVolume.h"
#include "Renderer/ModelPose.h"
#include "Renderer/ObjectMotion.h"
#include "Renderer/ReflectionProbes.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/RenderSettings.h"
#include "Renderer/ShadowMap.h"
#include "Renderer/SkinningBuffer.h"
#include "Renderer/WeaponShadow.h"

#include <glm/mat4x4.hpp>
#include <functional>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <entt/entt.hpp>

namespace Abomination::Renderer
{
    class AmbientOcclusion;
    class PlanarReflection;
    class ScreenReflections;

    // What one call of DrawMeshes sent to the GPU, for the debug overlay.
    struct RenderStatistics
    {
        // glDrawElements calls: one per drawn mesh. Every call has a cost of its own on the CPU and in the driver, so
        // thousands of small draws are slower than a few large ones, even with the same number of triangles.
        int drawCallCount = 0;
        int triangleCount = 0;

        // Adds the numbers of another drawing (the weapon, the hands) to these.
        RenderStatistics& operator+=(const RenderStatistics& other) noexcept
        {
            drawCallCount += other.drawCallCount;
            triangleCount += other.triangleCount;
            return *this;
        }
    };

    // The light of a frame, ready for the Lit shader: in the coordinates of the camera the scene is seen from, because
    // the shader lights there (the weapon in the hands is drawn in those coordinates directly, without the world).
    class LevelSunShadow;

    struct SceneLighting
    {
        // Towards the sun (length 1), its light, and the light from everywhere (see RenderSettings::sunPreview).
        glm::vec3 sunDirection{0.0f, 1.0f, 0.0f};
        glm::vec3 sunColor{0.0f};
        glm::vec3 ambientColor{0.0f};

        // How many lights the light buffer holds this frame, and how many of them, at its start, are not static (see
        // LightBuffer::Upload).
        int lightCount = 0;
        int dynamicLightCount = 0;

        // The same lights as the buffer holds them, in the coordinates of the camera: a model is given only the ones that
        // reach it (see GatherLampsReaching).
        std::span<const ShaderLight> lights;

        // Whether a wall stands between from and to (the coordinates of the camera): the middle of a model and a lamp.
        // The lamps light models without shadows (only the flashlight has a shadow map), so without this a lantern behind
        // a wall lit the dogs, the props and the weapon in the hands on the other side of it. A lamp blocked from the
        // middle of a model is left out of its lamps. Empty: nothing is blocked. The renderer does not know the walls of
        // the level; the application does (see Application::IsLightBlocked).
        std::function<bool(const glm::vec3& from, const glm::vec3& to)> isLightBlocked;

        // The fog of the frame (density 0 when it is off) and the height of the eyes in the world, where every way through
        // the fog starts (see CalculateFogTransmittance).
        Fog fog;
        float cameraHeight = 0.0f;

        // The baked lightmap of the level, which lights its faces instead of the static lights and the sun; nullptr while
        // the level has none (not baked yet, or its map changed since): then they light it as before.
        const GLTexture* lightmap = nullptr;

        // The light of the fires of its faces, baked with it (see GLTexture::CreateFireLightmap), and how many fires the
        // fire buffer holds this frame (see FireBuffer): the faces flicker with their fires. nullptr and 0 without them.
        const GLTexture* fireLightmap = nullptr;
        int fireCount = 0;

        // The baked light probes of the level, which light the models and the weapon instead of the sun preview and the
        // ambient light; nullptr while the level has none. They need the light of the sun itself (its color times its
        // intensity, not the preview) and the way from the coordinates of the camera back into the world.
        const LightProbeVolume* probes = nullptr;
        glm::vec3 probeSunColor{0.0f};
        glm::mat4 viewToWorld{1.0f};

        // The reflection probes of the level (see ReflectionProbes), nullptr without them (the reflections off, or while
        // they are being captured: a probe does not see the reflections of the others).
        const ReflectionProbes* reflections = nullptr;

        // The screen-space reflections (see ScreenReflections), only for the world seen from the eyes: they walk over the
        // depth of ambientOcclusion, which must be given too, and read the history of the last frame. nullptr elsewhere
        // (the weapon, with its own projection; the reflection of the water; the probes), or off.
        const ScreenReflections* screenReflections = nullptr;

        // The creatures mirrored in the puddles, drawn before the scene (see PuddleMirror): their picture, its alpha 1 where
        // a creature is, and a sphere around each of them (the coordinates of the camera, the radius in w), which the
        // screen-space reflections leave out: they are in the picture already, and whole. nullptr without any.
        const PlanarReflection* creatureReflection = nullptr;
        std::span<const glm::vec4> mirroredCreatures;

        // The plane that cuts away what is under the water, in the reflection of the water (see PlanarReflection);
        // ignored elsewhere (GL_CLIP_DISTANCE0 is off).
        glm::vec4 clipPlane{0.0f};

        // The fog volume of the frame (see FogVolume), filled while the level has probes, and 1 / the size of the scene in
        // pixels, to find the column of a pixel in it.
        const GLTexture* fogVolume = nullptr;
        glm::vec2 inverseScreenSize{0.0f};

        // The seconds the wind has blown, for the swaying grass (see MeshRenderer::windSway).
        float windTime = 0.0f;

        // The shadow map of the light that throws shadows this frame (see ShadowMap.h; the light is marked in the light
        // buffer), nullptr without one; the matrix that takes a point from the coordinates of the camera to the texture
        // of the map (x and y 0..1 across it, z its depth 0..1); how far apart the reads of its soft edge are (texels).
        const ShadowMap* shadowMap = nullptr;
        glm::mat4 viewToShadow{1.0f};
        float shadowSoftness = 0.0f;

        // The shadow map of the sun (see CalculateSunShadowMatrix), which holds only what moves (see
        // ShadowCasters::MovingModels): the shadows of the dogs and the bodies on the ground and on each other. nullptr
        // without one; the matrix takes a point from the coordinates of the camera into its texture, as viewToShadow.
        const ShadowMap* sunShadowMap = nullptr;
        glm::mat4 viewToSunShadow{1.0f};

        // The shadow of the sun of the whole level (see LevelSunShadow), for the sun on the models: the probes, a meter
        // apart, saw the sun next to a prop in the shade of a roof and lit it. nullptr without one; the matrix takes a
        // point from the coordinates of the camera into its texture.
        const LevelSunShadow* levelSunShadow = nullptr;
        glm::mat4 viewToLevelSun{1.0f};

        // How much brighter the light from everywhere (the probes) is on what is drawn: 1 for the world; more for the
        // weapon in the hands, which otherwise was a dark blur under a grey sky, its barrel and its wood one color.
        float ambientScale = 1.0f;

        // How many mipmap levels finer the maps of the materials are read (0, or below 0: finer). With FSR 3 the scene is
        // drawn smaller than the screen it is stretched over: read at the level of the screen, as AMD advises (see
        // Fsr3::CalculateMipBias), its textures stay as sharp as at the full size.
        float mipBias = 0.0f;

        // The ambient occlusion of the frame (see AmbientOcclusion), nullptr without one (off, or for the weapon in the
        // hands, which is not in it), and how deep it darkens the light from everywhere (the power of the openness, see
        // AmbientOcclusionSettings::strength).
        const AmbientOcclusion* ambientOcclusion = nullptr;
        float ambientOcclusionStrength = 0.0f;

        // For the weapon in the hands: its own shadow map (see Renderer/WeaponShadow.h), the light it is the shadow of
        // (NoWeaponShadow for everything else) and the matrix from the coordinates of the camera into the map.
        const ShadowMap* weaponShadowMap = nullptr;
        int weaponShadowLight = NoWeaponShadow;
        glm::mat4 viewToWeaponShadow{1.0f};
    };

    // The light of a frame seen through view: the sun of the level turned into the coordinates of the camera (lighting
    // only as much as RenderSettings::sunPreview asks), the light from everywhere, and the fog of the level as the
    // settings want it. The lights of the level are uploaded separately (see LightBuffer), and their number set into
    // lightCount.
    [[nodiscard]] SceneLighting CalculateSceneLighting(const View& view, const RenderSettings& settings, const Sun& sun,
                                                       const Fog& fog);

    // Shaders the render system draws with on its own, whatever shader an entity has chosen.
    struct SystemShaders
    {
        // Draws every mesh in one color when the wireframe is on (see RenderSettings).
        ShaderHandle wireframe;

        // Draws DebugLines (see DebugLineRenderer).
        ShaderHandle debugLines;

        // Draws sprites: particles, the muzzle flash, marks on walls (see SpriteRenderer).
        ShaderHandle sprites;

        // The same for solid sprites, which also write their motion: leaves in the wind (see SpriteBlend::Solid).
        ShaderHandle solidSprites;

        // Draws the glowing lines around the things to pick up (see DrawModelOutlines).
        ShaderHandle modelOutline;

        // Draws the wisps of fog creeping over the ground (see FogWispRenderer).
        ShaderHandle fogWisps;

        // Draws the game interface: the HUD, menus (see RmlUiRendererBackend).
        ShaderHandle gameUI;

        // Draws the ring of the weapon wheel (see WeaponWheelRenderer).
        ShaderHandle weaponWheel;

        // Draws the title of the main menu (see MenuTitleRenderer).
        ShaderHandle menuTitle;

        // Draws the fog behind an item of a menu under the mouse (see MenuFogRenderer).
        ShaderHandle menuFog;

        // Draws the fill of the groove on the loading screen (see LoadingFillRenderer).
        ShaderHandle loadingFill;

        // Blurs and draws the level behind the pause menu (see PauseBackdrop).
        ShaderHandle pauseBackdrop;

        // Writes the HDR scene onto the screen (see SceneFramebuffer).
        ShaderHandle present;
        ShaderHandle fxaa;
        ShaderHandle fsrUpscale;
        ShaderHandle fsrSharpen;

        // Draws the faces of sky brushes as the sky (see DrawSky).
        ShaderHandle sky;
        // Draws the surface of water (see WaterRenderer).
        ShaderHandle water;
        // Draws the depth of every mesh into a shadow map (see DrawShadowCasters): shadowDepth for a surface that cuts
        // shapes out of itself (it reads the texture), shadowDepthOpaque for every other (it reads nothing, see OPAQUE in
        // ShadowDepth.frag).
        ShaderHandle shadowDepth;
        ShaderHandle shadowDepthOpaque;
        // The depth prepass of an opaque surface that also writes how far it moved with its object (see ObjectMotion).
        ShaderHandle depthPrepassMotion;

        // The Lit shader most meshes and models choose, and its variant for surfaces that cut nothing out of themselves,
        // which the render system draws them with instead (see OPAQUE in Lit.frag): the GPU then tests the depth of a
        // pixel before it lights it, and skips the lighting of what is hidden behind nearer surfaces.
        ShaderHandle lit;
        ShaderHandle litOpaque;

        // The variant of litOpaque for a face of the level lit by its lightmap, without what only models need (see
        // LIGHTMAPPED in Lit.frag): smaller, so a video card built into the processor runs it faster.
        ShaderHandle litLevel;
    };

    // Loads the system shaders. Called once at startup, after the stores are created.
    [[nodiscard]] SystemShaders LoadSystemShaders(ShaderStore& shaders);

    // Where an entity is drawn this frame: between its last two ticks if it moves in ticks (1: where it is in the last one),
    // with its DrawOffset.
    [[nodiscard]] Core::Transform CalculateEntityDrawnTransform(const entt::registry& registry, entt::entity entity,
                                                                float interpolationFactor);

    // The render system: draws every entity that has a Core::Transform and a MeshRenderer or a ModelRenderer, as seen from
    // the view.
    // Entities with a Core::PreviousTransform are drawn at fraction interpolationFactor of the way from their previous
    // to their current transform (see Core/Scene/TransformInterpolation.h); the others at their current transform.
    // settings choose how to draw: filled, with the shader of every entity, or as a wireframe, with the wireframe shader
    // of systemShaders for every entity. A model with a skeleton is drawn in the pose of its Renderer::ModelPose, or at
    // rest without one; skinning holds the joint matrices of the skinned mesh being drawn. Only reads the registry:
    // drawing never changes the game. lighting is the light of the frame (see CalculateSceneLighting). selection can
    // leave some out (see MeshSelection).
    // Returns how much was drawn.
    struct MeshSelection
    {
        // False leaves out the models that move (those with a ModelPose: the dogs): a reflection probe sees the level as
        // it always is, not a dog that stood by it when the level loaded.
        bool drawsMovingModels = true;

        // False leaves out the meshes that sway in the wind (the grass): too small to matter in a reflection.
        bool drawsSwayingMeshes = true;

        // Not empty: only the models of these entities are drawn, nothing else (the creatures of a puddle).
        std::span<const entt::entity> onlyModels;

        // Meters: what lies wholly farther from the eyes is left out (0: nothing is).
        float maximumDistance = 0.0f;

        // The depth of the opaque surfaces was drawn already (DrawDepthPrepass, with the same view): they are drawn only
        // where they are that depth (GL_EQUAL), without writing it again, so a pixel is lit only for the face in front.
        // What cuts shapes out of itself (leaves, grilles) is drawn as before, with its own depth.
        bool followsDepthPrepass = false;

        // Only the depth of the opaque surfaces (see DrawDepthPrepass).
        bool isDepthPrepass = false;

        // With isDepthPrepass: also how far every pixel moved with its object, into the second output of the shader (see
        // SceneFramebuffer::BeginObjectMotion). Where the objects were is tracked in objectMotion; both places are seen by
        // previousViewProjection, the camera of the frame before without its jitter.
        ObjectMotion* objectMotion = nullptr;
        glm::mat4 previousViewProjection{1.0f};
    };
    RenderStatistics DrawMeshes(const entt::registry& registry, const View& view, float interpolationFactor,
                                const RenderAssets& assets, const SystemShaders& systemShaders,
                                const RenderSettings& settings, const SceneLighting& lighting, SkinningBuffer& skinning,
                                const MeshSelection& selection = {});

    // What is drawn into a shadow map:
    //   Everything   - the level and every model (the flashlight: nothing of its shadows is baked);
    //   MovingModels - only the models whose shadows are not baked (see ModelRenderer::hasBakedShadow): the dogs, the
    //                  bodies, the gibs. The sun: the lightmap holds the shadows of the level and of the trees already.
    //   StaticLevel  - what never moves and is not glass: the faces of the level and the models standing in it, not the
    //                  grass (the shadow of the whole level for the light shafts in the fog, see LevelSunShadow);
    //   StainedGlass - only the faces of stained glass (see Material::transmission), writing the color they let through;
    //   SceneDepth   - everything, as Everything, but seen by the camera of the frame: only the front of every face, and
    //                  no depth offset (used by DrawSceneDepth only).
    //   SceneCutOuts - as SceneDepth, only the surfaces that cut shapes out of themselves (the leaves, the grass, the
    //                  grilles): the depth prepass leaves them out (see DrawDepthPrepass).
    enum class ShadowCasters
    {
        Everything,
        MovingModels,
        StaticLevel,
        StainedGlass,
        SceneDepth,
        SceneCutOuts,
    };

    // Draws every mesh and model of the registry (those casters asks for) that may lie in the view of a light
    // (shadowMatrix, see CalculateSpotShadowMatrix or CalculateSunShadowMatrix) into the shadow map that is bound (see
    // ShadowMap::Begin), only their depth, with the shadow depth shader of systemShaders: what the light sees, so what
    // throws shadows. Both sides of every face: a single wall of grass throws a shadow from either side. Placed between
    // their last two ticks like DrawMeshes. Returns how much was drawn.
    RenderStatistics DrawShadowCasters(const entt::registry& registry, const glm::mat4& shadowMatrix,
                                       const glm::vec3& lightPosition, float interpolationFactor,
                                       const RenderAssets& assets, const SystemShaders& systemShaders,
                                       const RenderSettings& settings, const SceneLighting& lighting,
                                       SkinningBuffer& skinning, ShadowCasters casters = ShadowCasters::Everything);

    // The depth prepass: the depth of the opaque surfaces of what DrawMeshes draws for view (chosen and placed exactly as
    // it chooses and places them), into the framebuffer that is bound, its colors left alone. DrawMeshes with
    // followsDepthPrepass then lights each pixel once. What cuts shapes out of itself is left to DrawMeshes: its shapes
    // there are read after the relief of the surface, and would not match. Returns how much was drawn.
    RenderStatistics DrawDepthPrepass(const entt::registry& registry, const View& view, float interpolationFactor,
                                      const RenderAssets& assets, const SystemShaders& systemShaders,
                                      const RenderSettings& settings, const SceneLighting& lighting,
                                      SkinningBuffer& skinning, ObjectMotion* objectMotion = nullptr,
                                      const glm::mat4& previousViewProjection = glm::mat4(1.0f));

    // Draws the depth of everything DrawMeshes would draw for view into the framebuffer that is bound (the ambient
    // occlusion works from it, see AmbientOcclusion), with the shadow depth shader: only the front of every face, culled
    // and placed as DrawMeshes places them. isCutOutsOnly: only what the depth prepass leaves out (see
    // ShadowCasters::SceneCutOuts), over its depth. Returns how much was drawn.
    RenderStatistics DrawSceneDepth(const entt::registry& registry, const View& view, float interpolationFactor,
                                    const RenderAssets& assets, const SystemShaders& systemShaders,
                                    const RenderSettings& settings, const SceneLighting& lighting, SkinningBuffer& skinning,
                                    bool isCutOutsOnly = false);

    // The projection the weapon in the hands is drawn with (see DrawWeaponViewModel): its own vertical field of view (radians)
    // and near and far planes close to the eyes. Sprites drawn with the weapon (its muzzle flash) use it too.
    [[nodiscard]] glm::mat4 CalculateWeaponViewModelProjection(float verticalFOV, float aspectRatio);

    // A part of a model moved from its place in the model (meters, in the coordinates of the model): the pump of a
    // shotgun pulled back. partName is the name the artist gave the part (see ModelPart::name).
    struct ModelPartOffset
    {
        std::string_view partName;
        glm::vec3 offset{0.0f};
    };

    // Draws the weapon in the hands of the player (a "view model"), after the world: over everything drawn before, with
    // its own field of view (verticalFOV, radians), so it never goes into walls and a wider field of view of the world
    // does not stretch it. eyeSpaceMatrix places the model relative to the eyes: meters, +X to the right, +Y up, -Z
    // forward (the direction the player looks). aspectRatio is that of the window (above 0). partOffsets move parts of
    // the model (the pump), the others stay where the model has them. pose draws a model with a skeleton in a pose (the
    // hands); clearsDepth false draws it with what was drawn before (the hands after the weapon, so they hold it). worldView
    // draws it in the world instead, seen through that view, eyeSpaceMatrix then placing it in the world (the free-fly
    // camera looking at the weapon in the hands of the player). drawsDepthOnly draws only its depth, with the shadow depth
    // shader (the ambient occlusion of the weapon works from it, see AmbientOcclusion).
    //
    // objectMotion draws, instead of the colors, how far every pixel of it moved on the screen since the frame before
    // (into the picture of SceneFramebuffer::BeginObjectMotion, over the depth the weapon has just drawn): where it was is
    // tracked in objectMotion under motionKey (one for the weapon, one for the hands).
    RenderStatistics DrawWeaponViewModel(ModelHandle model, const glm::mat4& eyeSpaceMatrix, float verticalFOV,
                                         float aspectRatio, const RenderAssets& assets, ShaderHandle shader,
                                         const SystemShaders& systemShaders, const RenderSettings& settings,
                                         const SceneLighting& lighting, SkinningBuffer& skinning,
                                         std::span<const ModelPartOffset> partOffsets = {}, const ModelPose* pose = nullptr,
                                         bool clearsDepth = true, const View* worldView = nullptr,
                                         bool drawsDepthOnly = false, const glm::vec2& screenShift = glm::vec2(0.0f),
                                         ObjectMotion* objectMotion = nullptr, entt::entity motionKey = entt::null);
}
