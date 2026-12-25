#include "Renderer/RenderSystem.h"
#include "Renderer/PlanarReflection.h"
#include "Renderer/ScreenReflections.h"
#include "Renderer/Camera/Frustum.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Core/Scene/TransformInterpolation.h"
#include "Renderer/AmbientOcclusion.h"
#include "Renderer/DrawOffset.h"
#include "Renderer/FogVolume.h"
#include "Renderer/LevelSunShadow.h"
#include "Renderer/Lightmap.h"
#include "Renderer/MeshRenderer.h"
#include "Renderer/ModelPose.h"
#include "Renderer/ModelRenderer.h"
#include "Renderer/OpenGL/GLCommandCounts.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/RenderCommands.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/StainedGlass.h"
#include "Renderer/TemporalAntiAliasing.h"

#include <glad/gl.h>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <optional>
#include <span>
#include <vector>

namespace Abomination::Renderer
{
    namespace
    {
        // The weapon in the hands is never farther than a meter from the eyes, so its near and far planes are much
        // closer than those of the world: the barrel may come within centimeters of the eyes without being cut off.
        constexpr float WeaponViewModelNearPlane = 0.01f;
        constexpr float WeaponViewModelFarPlane = 10.0f;

        // Sets the states every drawing pass starts with.
        void BeginMeshPass(const RenderSettings& settings)
        {
            // Depth test: for every pixel the depth buffer remembers how far the closest surface drawn there is.
            // A new pixel is drawn only if it is closer (GL_LESS, the default); otherwise it is hidden and thrown away.
            // Without it, objects drawn later would cover closer objects drawn earlier.
            glEnable(GL_DEPTH_TEST);

            // Face culling: triangles whose back side faces the camera are skipped before they reach the fragment
            // shader. The back faces of a closed object are never visible anyway, so this halves the work. OpenGL decides
            // which side is which by the order of the vertices on the screen: counter-clockwise is the front (GL_CCW).
            glEnable(GL_CULL_FACE);

            // Polygon mode: how triangles are filled. GL_LINE draws only their edges (a wireframe), GL_FILL fills them.
            // It applies to both sides of triangles; back faces are still culled, so only the edges of visible faces
            // appear.
            glPolygonMode(GL_FRONT_AND_BACK, settings.isWireframeEnabled ? GL_LINE : GL_FILL);
        }

        // Back to filled triangles, so whatever is drawn next (the debug overlay) is not affected.
        void EndMeshPass()
        {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }

        // What a pass has already set, so every mesh sets only what is its own (see DrawMesh). The uniforms of the scene
        // (the camera, the light, the fog) stay in a program until they are set again, the textures of the scene in their
        // units, a material in the program and the units of the material. On the Intel laptop every mesh setting all of it
        // again (some 60 uniforms and 14 textures, about 1200 meshes a frame) cost most of the 20 ms the processor spent on
        // a frame. One per pass, shared by the copies of the pass a model makes for its parts (see DrawModel).
        struct PassState
        {
            // The programs given the uniforms of the scene in this pass: a handful, so a list is enough.
            std::vector<const GLShaderProgram*> preparedPrograms;
            bool areSceneTexturesBound = false;

            // The program in use, and the material set last and in which program (none yet).
            const GLShaderProgram* program = nullptr;
            const GLShaderProgram* materialProgram = nullptr;
            std::optional<Material> material;

            // The depth test after the depth prepass (see DrawMesh): none set yet, or whether it is the opaque one.
            std::optional<bool> isOpaqueDepthTest;

            // Meshes waiting to be drawn together into a depth (see DrawShadowMesh): from one geometry, with one program,
            // where they are (the identity: the level). The arguments of glMultiDrawElementsBaseVertex, one of each per
            // mesh. Drawn by FlushBatch, before the pass ends.
            const Mesh::Geometry* batchGeometry = nullptr;
            const GLShaderProgram* batchProgram = nullptr;
            bool batchWritesMotion = false;
            std::vector<GLsizei> batchIndexCounts;
            std::vector<const void*> batchIndexOffsets;
            std::vector<GLint> batchBaseVertices;

            PassState() = default;
            PassState(const PassState&) = delete;
            PassState& operator=(const PassState&) = delete;
            // Every pass draws what it gathered (FlushBatch) before it ends.
            ~PassState() { assert(batchIndexCounts.empty()); }
        };

        void UseProgram(PassState& state, const GLShaderProgram& program);

        // Draws the meshes gathered for one call (see PassState::batchGeometry): all their triangles at once, each range
        // of indices with its own base vertex, as glDrawElementsBaseVertex would draw them one by one. Every mesh of the
        // batch is in place (the identity), not skinned and not swaying.
        void FlushBatch(PassState& state)
        {
            if (state.batchIndexCounts.empty())
                return;
            const GLShaderProgram& program = *state.batchProgram;
            UseProgram(state, program);
            if (state.batchWritesMotion)
                program.SetUniform(PreviousModelUniform, glm::mat4(1.0f));
            program.SetUniform(ModelUniform, glm::mat4(1.0f));
            program.SetUniform(IsSkinnedUniform, false);
            program.SetUniform(WindSwayUniform, 0.0f);
            program.SetUniform(WindHeightsUniform, glm::vec2(0.0f));
            state.batchGeometry->vertexArray.Bind();
            CountDraw();
            glMultiDrawElementsBaseVertex(GL_TRIANGLES, state.batchIndexCounts.data(), GL_UNSIGNED_INT,
                                          state.batchIndexOffsets.data(), static_cast<GLsizei>(state.batchIndexCounts.size()),
                                          state.batchBaseVertices.data());
            state.batchIndexCounts.clear();
            state.batchIndexOffsets.clear();
            state.batchBaseVertices.clear();
        }

        // Makes program the one in use, unless it is already.
        void UseProgram(PassState& state, const GLShaderProgram& program)
        {
            if (state.program == &program)
                return;
            program.Use();
            state.program = &program;
        }

        // Whether program is used for the first time in this pass: then the uniforms of the scene are to be set in it.
        bool PrepareProgram(PassState& state, const GLShaderProgram& program)
        {
            if (std::ranges::find(state.preparedPrograms, &program) != state.preparedPrograms.end())
                return false;
            state.preparedPrograms.push_back(&program);
            return true;
        }

        // What every mesh of one drawing pass shares: where the assets are, how to draw, where the scene is seen from, its
        // light, where the work is counted and where skinned meshes put their joints. Passed to DrawMesh as one value
        // instead of eight parameters repeated for every mesh.
        struct MeshPass
        {
            const RenderAssets& assets;
            const SystemShaders& systemShaders;
            const RenderSettings& settings;
            glm::mat4 viewMatrix{1.0f};
            glm::mat4 projectionMatrix{1.0f};
            const SceneLighting& lighting;
            RenderStatistics& statistics;
            SkinningBuffer& skinning;
            PassState& state;

            // Drawing a shadow map (see DrawShadowCasters): every mesh with the shadow depth shader, only its depth; with
            // the color the stained glass lets through (its GlassClarity) when that is drawn too, 0 otherwise.
            bool isShadowPass = false;
            float glassClarity = 0.0f;

            // The depth prepass (a shadow pass of the opaque surfaces only), and the lit pass after it (see
            // MeshSelection::followsDepthPrepass).
            bool isDepthPrepass = false;
            bool followsDepthPrepass = false;

            // The depth prepass that also writes the motion of the objects (see MeshSelection::objectMotion).
            ObjectMotion* objectMotion = nullptr;
            glm::mat4 previousViewProjection{1.0f};

            // Only the surfaces that cut shapes out of themselves (see ShadowCasters::SceneCutOuts).
            bool isCutOutsOnly = false;

            // The lights a model is lit by (see GatherLampsReaching), set by DrawModel for its parts; without a list
            // (hasLampList false) the shader goes through all lights, or only the dynamic ones for a face with a lightmap.
            bool hasLampList = false;
            std::span<const int> lamps;
        };

        // Whether the material cuts nothing out of its surface: its texture has no transparent texel (see
        // GLTexture::HasCutOuts) and its color factor is not transparent either. Such a surface is drawn with the variants
        // of the shaders that never discard a pixel.
        bool IsOpaque(const TextureStore& textures, const Material& material)
        {
            constexpr float CutOutAlpha = GLTexture::CutOutAlpha / 255.0f;
            return !textures.Get(material.baseColor).HasCutOuts() && material.baseColorFactor.a >= CutOutAlpha;
        }

        // Draws one mesh into a shadow map: placed as DrawMesh places it, with the color texture only for the shapes it
        // cuts out (see ShadowDepth.frag). A surface that cuts nothing out (its texture has no transparent texel, its color
        // factor is opaque) and lets no colored light through is drawn with the shader that reads nothing, so the GPU drops
        // its hidden pixels early (see OPAQUE in ShadowDepth.frag).
        // With the motion of the objects (MeshPass::objectMotion), previousModelMatrix is where the mesh was the frame
        // before (none: where it is now).
        void DrawShadowMesh(const MeshPass& pass, const Material& material, const Mesh& mesh, const glm::mat4& modelMatrix,
                            bool isSkinned, float windSway, glm::vec2 windHeights, const glm::mat4* previousModelMatrix)
        {
            const GLTexture& baseColor = pass.assets.textures.Get(material.baseColor);
            const bool isOpaque = IsOpaque(pass.assets.textures, material) && pass.glassClarity == 0.0f;
            // The motion is written only by the shader of opaque surfaces (see MOTION in ShadowDepth.frag): the others,
            // whose shader has no second output, would write nothing defined into its picture.
            const bool isOpaqueOnly = pass.isDepthPrepass || pass.objectMotion != nullptr;
            if ((isOpaqueOnly && !isOpaque) || (pass.isCutOutsOnly && isOpaque))
                return;
            const bool writesMotion = pass.objectMotion != nullptr && isOpaque;
            const ShaderHandle shader = writesMotion ? pass.systemShaders.depthPrepassMotion
                                        : isOpaque   ? pass.systemShaders.shadowDepthOpaque
                                                     : pass.systemShaders.shadowDepth;
            const GLShaderProgram& program = pass.assets.shaders.Get(shader);
            UseProgram(pass.state, program);
            // What the whole pass shares, once a program (the shader of the motion writes motion for every mesh, and only
            // the shader of cut-outs has the uniforms of the glass: setting one a program does not have is an OpenGL
            // error).
            if (PrepareProgram(pass.state, program))
            {
                if (writesMotion)
                {
                    program.SetUniform(PreviousViewProjectionUniform, pass.previousViewProjection);
                    program.SetUniform(PreviousWindTimeUniform, pass.objectMotion->GetPreviousWindTime());
                }
                program.SetUniform(ViewUniform, pass.viewMatrix);
                program.SetUniform(ProjectionUniform, pass.projectionMatrix);
                program.SetUniform(WindTimeUniform, pass.lighting.windTime);
                if (!isOpaque)
                    program.SetUniform(TransmissionUniform, pass.glassClarity);
            }
            // An opaque mesh of the level (in place, still, not swaying) is gathered and drawn with the others of its
            // geometry in one call (see FlushBatch): their depth is the same in any order. On the Intel laptop one draw
            // costs the processor a few microseconds, and the level is some 400 of them in every pass of depth.
            const glm::mat4 identity(1.0f);
            const bool isBatched = isOpaque && !isSkinned && windSway == 0.0f && modelMatrix == identity &&
                                   (previousModelMatrix == nullptr || *previousModelMatrix == identity);
            if (isBatched)
            {
                PassState& state = pass.state;
                if (state.batchGeometry != &mesh.GetGeometry() || state.batchProgram != &program)
                {
                    FlushBatch(state);
                    state.batchGeometry = &mesh.GetGeometry();
                    state.batchProgram = &program;
                    state.batchWritesMotion = writesMotion;
                }
                const Mesh::DrawRange range = mesh.GetDrawRange();
                state.batchIndexCounts.push_back(static_cast<GLsizei>(range.indexCount));
                state.batchIndexOffsets.push_back(
                    reinterpret_cast<const void*>(std::uintptr_t{range.firstIndex} * sizeof(std::uint32_t)));
                state.batchBaseVertices.push_back(range.baseVertex);
                ++pass.statistics.drawCallCount;
                pass.statistics.triangleCount += static_cast<int>(mesh.GetIndexCount() / 3);
                return;
            }

            if (writesMotion)
                program.SetUniform(PreviousModelUniform, previousModelMatrix != nullptr ? *previousModelMatrix : modelMatrix);
            program.SetUniform(ModelUniform, modelMatrix);
            program.SetUniform(IsSkinnedUniform, isSkinned && mesh.IsSkinned());
            program.SetUniform(WindSwayUniform, windSway);
            program.SetUniform(WindHeightsUniform, windHeights);
            // The texture of the shapes cut out, when the material changes.
            if (!isOpaque && (pass.state.materialProgram != &program || pass.state.material != material))
            {
                CountMaterialChange();
                program.SetUniform(BaseColorFactorUniform, material.baseColorFactor);
                baseColor.Bind(AlbedoTextureUnit);
                pass.state.materialProgram = &program;
                pass.state.material = material;
            }
            mesh.Draw();

            ++pass.statistics.drawCallCount;
            pass.statistics.triangleCount += static_cast<int>(mesh.GetIndexCount() / 3);
        }

        // Gives the program the maps and numbers of the material (see Lit.frag). A map the material does not have is read
        // as a built-in texture of one texel: flat, white (the factor alone) or black.
        void SetMaterial(const MeshPass& pass, const GLShaderProgram& program, const Material& material)
        {
            CountMaterialChange();
            const TextureStore& textures = pass.assets.textures;
            textures.Get(material.baseColor).Bind(AlbedoTextureUnit);
            textures.Get(material.normal, BuiltInTexture::FlatNormal).Bind(NormalTextureUnit);
            textures.Get(material.metalRoughness, BuiltInTexture::White).Bind(MetalRoughnessTextureUnit);
            textures.Get(material.emissive, BuiltInTexture::Black).Bind(EmissiveTextureUnit);
            textures.Get(material.height, BuiltInTexture::White).Bind(HeightTextureUnit);

            program.SetUniform(BaseColorFactorUniform, material.baseColorFactor);
            program.SetUniform(RoughnessFactorUniform, material.roughnessFactor);
            program.SetUniform(MetalnessFactorUniform, material.metalnessFactor);
            program.SetUniform(NormalScaleUniform, material.normalScale);
            program.SetUniform(SpecularFactorUniform, material.specularFactor);
            program.SetUniform(EmissiveFactorUniform, material.emissiveFactor);
            program.SetUniform(TransmissionUniform, material.transmission);

            // Without a height map the depth is 0, and the shader skips parallax.
            const float parallaxScale = pass.settings.isParallaxEnabled ? pass.settings.parallaxDepthScale : 0.0f;
            program.SetUniform(ParallaxDepthUniform, material.parallaxDepth * parallaxScale);
        }

        // Binds the textures of the scene the Lit shader reads (the shadows, the occlusion, the lightmaps, the probes, the
        // reflections, the fog): once a pass, as they are the same for every program.
        void BindSceneTextures(const MeshPass& pass)
        {
            // The shadow map of the light marked in the light buffer, if there is one this frame: the shader reads it only
            // for that light.
            if (pass.lighting.shadowMap != nullptr)
                pass.lighting.shadowMap->BindTexture(ShadowMapTextureUnit);
            if (pass.lighting.sunShadowMap != nullptr)
                pass.lighting.sunShadowMap->BindTexture(SunShadowMapTextureUnit);
            if (pass.lighting.levelSunShadow != nullptr)
                pass.lighting.levelSunShadow->Bind(LevelSunDepthTextureUnit, LevelGlassColorTextureUnit,
                                                   LevelGlassDepthTextureUnit);
            // The ambient occlusion, which darkens only the light from everywhere (the lightmap without the sun, the probes).
            if (pass.lighting.ambientOcclusion != nullptr)
                pass.lighting.ambientOcclusion->BindTexture(AmbientOcclusionTextureUnit);
            if (pass.lighting.weaponShadowMap != nullptr)
                pass.lighting.weaponShadowMap->BindTexture(WeaponShadowMapTextureUnit);

            // Only the faces of the level read the lightmaps (see UsesLightmapUniform); bound for all, read by those.
            if (pass.lighting.lightmap != nullptr)
                pass.lighting.lightmap->Bind(LightmapTextureUnit);
            if (pass.lighting.fireLightmap != nullptr)
                pass.lighting.fireLightmap->Bind(FireLightmapTextureUnit);

            // The reflection probes, once they are captured: what shiny surfaces reflect.
            const ReflectionProbes* reflections = pass.lighting.reflections;
            if (reflections != nullptr && reflections->IsCaptured())
                reflections->Bind(ReflectionProbesTextureUnit, ReflectionProbesStorageBinding);

            // The screen-space reflections: the depth of the frame they walk over and the last frame's picture.
            if (pass.lighting.screenReflections != nullptr && pass.lighting.ambientOcclusion != nullptr)
            {
                pass.lighting.ambientOcclusion->BindDepthTexture(ScreenReflectionDepthTextureUnit);
                pass.lighting.screenReflections->BindHistory(ScreenReflectionHistoryTextureUnit);
            }

            if (pass.lighting.creatureReflection != nullptr)
                pass.lighting.creatureReflection->BindColorTexture(CreatureReflectionTextureUnit);

            // The probes, once the level has them: they light everything without a lightmap (models, the weapon).
            if (const LightProbeVolume* probes = pass.lighting.probes; probes != nullptr)
            {
                probes->red.Bind(ProbeRedTextureUnit);
                probes->green.Bind(ProbeGreenTextureUnit);
                probes->blue.Bind(ProbeBlueTextureUnit);
                probes->sun.Bind(ProbeSunTextureUnit);
            }

            // The light of the fog in front of the pixel, from the fog volume of the frame.
            if (pass.lighting.fogVolume != nullptr)
                pass.lighting.fogVolume->Bind(FogVolumeTextureUnit);
        }

        // Gives the program the camera and the light of the scene (see Lit.frag): once a pass for every program, as they
        // stay in it while the pass draws.
        void SetSceneUniforms(const MeshPass& pass, const GLShaderProgram& program)
        {
            program.SetUniform(ViewToShadowUniform, pass.lighting.viewToShadow);
            program.SetUniform(ShadowSoftnessUniform, pass.lighting.shadowSoftness);
            program.SetUniform(HasSunShadowUniform, pass.lighting.sunShadowMap != nullptr);
            program.SetUniform(ViewToSunShadowUniform, pass.lighting.viewToSunShadow);
            program.SetUniform(HasLevelSunShadowUniform, pass.lighting.levelSunShadow != nullptr);
            program.SetUniform(ViewToLevelSunUniform, pass.lighting.viewToLevelSun);
            program.SetUniform(AmbientScaleUniform, pass.lighting.ambientScale);
            program.SetUniform(MipBiasUniform, pass.lighting.mipBias);

            program.SetUniform(HasAmbientOcclusionUniform, pass.lighting.ambientOcclusion != nullptr);
            program.SetUniform(AmbientOcclusionStrengthUniform, pass.lighting.ambientOcclusionStrength);
            program.SetUniform(SkippedPartsUniform, pass.settings.skippedLitParts);
            program.SetUniform(WeaponShadowLightUniform,
                               pass.lighting.weaponShadowMap != nullptr ? pass.lighting.weaponShadowLight : NoWeaponShadow);
            program.SetUniform(ViewToWeaponShadowUniform, pass.lighting.viewToWeaponShadow);

            program.SetUniform(SunDirectionUniform, pass.lighting.sunDirection);
            program.SetUniform(SunColorUniform, pass.lighting.sunColor);
            program.SetUniform(AmbientColorUniform, pass.lighting.ambientColor);
            program.SetUniform(LightCountUniform, pass.lighting.lightCount);
            program.SetUniform(DynamicLightCountUniform, pass.lighting.dynamicLightCount);
            program.SetUniform(FogColorUniform, pass.lighting.fog.color);
            program.SetUniform(FogDensityUniform, pass.lighting.fog.density);
            program.SetUniform(FogHeightFalloffUniform, pass.lighting.fog.heightFalloff);
            program.SetUniform(FogBaseHeightUniform, pass.lighting.fog.baseHeight);
            program.SetUniform(CameraHeightUniform, pass.lighting.cameraHeight);
            program.SetUniform(LightmapSizeUniform, glm::vec2(static_cast<float>(LightmapAtlasSize)));

            const ReflectionProbes* reflections = pass.lighting.reflections;
            const bool hasReflections = reflections != nullptr && reflections->IsCaptured();
            program.SetUniform(ReflectionProbeCountUniform, hasReflections ? reflections->GetCount() : 0);
            program.SetUniform(ClipPlaneUniform, pass.lighting.clipPlane);

            // The matrix from the coordinates of the camera onto the last frame's picture (into the world, then as the
            // last frame saw it).
            const ScreenReflections* screenReflections = pass.lighting.screenReflections;
            const bool hasScreenReflections = screenReflections != nullptr && pass.lighting.ambientOcclusion != nullptr;
            program.SetUniform(HasScreenReflectionsUniform, hasScreenReflections);
            if (hasScreenReflections)
                program.SetUniform(ViewToHistoryUniform,
                                   screenReflections->GetHistoryWorldToClip() * pass.lighting.viewToWorld);

            // The creatures in the puddles (0: none).
            const bool hasCreatures = pass.lighting.creatureReflection != nullptr;
            const std::span<const glm::vec4> creatures =
                hasCreatures ? pass.lighting.mirroredCreatures : std::span<const glm::vec4>();
            assert(creatures.size() <= MaximumMirroredCreatures);
            program.SetUniform(MirroredCreatureCountUniform, static_cast<int>(creatures.size()));
            if (!creatures.empty())
                program.SetUniform(MirroredCreaturesUniform, creatures);

            const LightProbeVolume* probes = pass.lighting.probes;
            program.SetUniform(HasProbesUniform, probes != nullptr);
            program.SetUniform(ViewToWorldUniform, pass.lighting.viewToWorld);
            program.SetUniform(ProbeSunColorUniform, pass.lighting.probeSunColor);
            if (probes != nullptr)
                SetProbeGridUniforms(program, *probes,
                                     {.corner = ProbeCornerUniform, .scale = ProbeScaleUniform,
                                      .coarseCorner = ProbeCoarseCornerUniform, .coarseScale = ProbeCoarseScaleUniform,
                                      .fineSize = ProbeFineSizeUniform, .coarseSize = ProbeCoarseSizeUniform});

            program.SetUniform(FogVolumeDepthsUniform, glm::vec2(FogVolume::NearDepth, FogVolume::FarDepth));
            program.SetUniform(InverseScreenSizeUniform, pass.lighting.inverseScreenSize);
            program.SetUniform(HasFogVolumeUniform, pass.lighting.fogVolume != nullptr);
            program.SetUniform(ShadingViewUniform, static_cast<int>(pass.settings.shadingView));
            program.SetUniform(ParallaxStepCountUniform, pass.settings.parallaxStepCount);
            program.SetUniform(SpecularAntiAliasingUniform, pass.settings.isSpecularAntiAliasingEnabled);
            program.SetUniform(WindTimeUniform, pass.lighting.windTime);
        }

        // Draws one mesh of its material, placed by modelMatrix and seen through the matrices of the pass. A skinned mesh
        // drawn isSkinned is bent by the pose its model uploaded into the skinning buffer (drawn unbent otherwise).
        // In wireframe mode every mesh is drawn with the wireframe shader instead of its own, which reads no material.
        void DrawMesh(const MeshPass& pass, ShaderHandle shader, const Material& material, MeshHandle meshHandle,
                      const glm::mat4& modelMatrix, bool isSkinned = false, bool usesLightmap = false,
                      float windSway = 0.0f, glm::vec2 windHeights = glm::vec2(0.0f),
                      const glm::mat4* previousModelMatrix = nullptr)
        {
            if (pass.isShadowPass)
            {
                DrawShadowMesh(pass, material, pass.assets.meshes.Get(meshHandle), modelMatrix, isSkinned, windSway,
                               windHeights, previousModelMatrix);
                return;
            }

            // After the depth prepass an opaque surface is drawn only where its own depth is (it was drawn by the same
            // test as there, IsOpaque), without writing it: the faces behind it fail the test before they are lit. One
            // that cuts out shapes writes its depth, as without the prepass.
            const bool isOpaque = IsOpaque(pass.assets.textures, material);
            if (pass.followsDepthPrepass && pass.state.isOpaqueDepthTest != isOpaque)
            {
                glDepthFunc(isOpaque ? GL_EQUAL : GL_LESS);
                glDepthMask(isOpaque ? GL_FALSE : GL_TRUE);
                pass.state.isOpaqueDepthTest = isOpaque;
            }

            // The Lit shader of a surface that cuts nothing out of itself is its variant that tests the depth first (see
            // SystemShaders::litOpaque).
            if (shader == pass.systemShaders.lit && isOpaque)
                shader = pass.systemShaders.litOpaque;
            // A face of the level with its lightmap, the smaller variant of that (see SystemShaders::litLevel); not in the
            // views of the data, which it leaves out.
            if (shader == pass.systemShaders.litOpaque && usesLightmap && pass.settings.shadingView == ShadingView::Final)
                shader = pass.systemShaders.litLevel;

            // The handles are turned into objects at the moment of use (see AssetCache::Get).
            const bool isWireframe = pass.settings.isWireframeEnabled;
            const GLShaderProgram& shaderProgram = pass.assets.shaders.Get(isWireframe ? pass.systemShaders.wireframe : shader);
            const Mesh& mesh = pass.assets.meshes.Get(meshHandle);

            // What the pass shares is set once (see PassState): the scene once a program, the textures of the scene once,
            // the material when it changes. The wireframe program has no uniforms of the light or of a material: setting
            // one it does not have is an OpenGL error.
            UseProgram(pass.state, shaderProgram);
            if (PrepareProgram(pass.state, shaderProgram))
            {
                shaderProgram.SetUniform(ViewUniform, pass.viewMatrix);
                shaderProgram.SetUniform(ProjectionUniform, pass.projectionMatrix);
                if (!isWireframe)
                    SetSceneUniforms(pass, shaderProgram);
            }
            if (!isWireframe && !pass.state.areSceneTexturesBound)
            {
                BindSceneTextures(pass);
                pass.state.areSceneTexturesBound = true;
            }

            // What is the mesh's own, for every mesh: a uniform stays set in the program until it is set again.
            shaderProgram.SetUniform(ModelUniform, modelMatrix);
            shaderProgram.SetUniform(IsSkinnedUniform, isSkinned && mesh.IsSkinned());
            if (!isWireframe)
            {
                if (pass.state.materialProgram != &shaderProgram || pass.state.material != material)
                {
                    SetMaterial(pass, shaderProgram, material);
                    pass.state.materialProgram = &shaderProgram;
                    pass.state.material = material;
                }
                // Only the grass sways, the rest must not keep its sway.
                shaderProgram.SetUniform(WindSwayUniform, windSway);
                shaderProgram.SetUniform(WindHeightsUniform, windHeights);

                // Only the faces of the level are lit by the lightmap; the flicker of the fires on them, if there are fires.
                shaderProgram.SetUniform(UsesLightmapUniform, usesLightmap);
                const bool hasFireLightmap = usesLightmap && pass.lighting.fireLightmap != nullptr;
                shaderProgram.SetUniform(FireCountUniform, hasFireLightmap ? pass.lighting.fireCount : 0);

                // The lights that reach a model (see DrawModel), or all of them.
                shaderProgram.SetUniform(LampListCountUniform, pass.hasLampList ? static_cast<int>(pass.lamps.size()) : -1);
                if (!pass.lamps.empty())
                    shaderProgram.SetUniform(LampListUniform, pass.lamps);
            }

            mesh.Draw();

            ++pass.statistics.drawCallCount;
            pass.statistics.triangleCount += static_cast<int>(mesh.GetIndexCount() / 3);
        }
    }

    namespace
    {
        // Where an entity is drawn this frame: between its last two ticks if it moves in ticks, otherwise where it is.
        Core::Transform CalculateEntityDrawnTransform(const entt::registry& registry, entt::entity entity,
                                                      float interpolationFactor)
        {
            Core::Transform drawn = Core::CalculateDrawnTransform(registry, entity, interpolationFactor);

            // A character gliding up a stair is drawn below its body, a dog on a stair tilted (see DrawOffset).
            if (const DrawOffset* drawOffset = registry.try_get<DrawOffset>(entity); drawOffset != nullptr)
            {
                drawn.position += glm::mix(drawOffset->previousOffset, drawOffset->offset, interpolationFactor);

                // Multiplied on the right, the tilt turns the model around its own right axis (after its facing), not
                // around the right axis of the world.
                const float pitch = glm::mix(drawOffset->previousPitch, drawOffset->pitch, interpolationFactor);
                drawn.rotation = drawn.rotation * glm::angleAxis(pitch, Core::LocalRight);
            }

            return drawn;
        }

        // Draws a model part by part, placed by placement (the entity in the world, or the weapon at the eyes). Each
        // part is first placed in the model, then the model is placed: matrices apply from right to left, so the part's
        // transform is on the right. A model with a skeleton is drawn in pose (the matrix of every joint, see ModelPose)
        // or, without one, at rest: its skinned parts are bent by the joints, and a part held by a joint goes where that
        // joint is. partOffsets move parts by name in the coordinates of the model (the pump of the shotgun).
        // previous: where the model was the frame before and in what pose, for the motion of the objects (see
        // MeshPass::objectMotion); none: where it is now.
        void DrawModel(const MeshPass& outerPass, const Model& model, ShaderHandle shader, const glm::mat4& placement,
                       const ModelPose* pose, std::span<const ModelPartOffset> partOffsets = {}, float windSway = 0.0f,
                       const ObjectMotion::Previous* previous = nullptr)
        {
            // A model that sways in the wind: its foot in the world (the bottom of its box, which is centered on its
            // origin) and its height, as placement scales it.
            const float height = model.size.y * glm::length(glm::vec3(placement[1]));
            const glm::vec2 windHeights(placement[3].y - height / 2.0f, windSway > 0.0f ? height : 0.0f);

            // The parts are lit only by the lights that reach the model (see GatherLampsReaching): the sphere around it
            // in the coordinates of the camera, where the lights are. Its middle is the origin of the model (the model is
            // centered on it, see Model::size); its radius half the diagonal of the box, scaled as placement scales the
            // model (its longest axis), with a quarter more for the legs of an animation that reach out of the box.
            MeshPass pass = outerPass;
            std::array<int, MaximumLampsPerModel> lamps{};
            if (!pass.isShadowPass)
            {
                constexpr float AnimationMargin = 1.25f;
                const glm::vec3 center = glm::vec3(pass.viewMatrix * placement * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
                const float scale = std::max({glm::length(glm::vec3(placement[0])), glm::length(glm::vec3(placement[1])),
                                              glm::length(glm::vec3(placement[2]))});
                const float radius = glm::length(model.size) / 2.0f * scale * AnimationMargin;
                int lampCount = GatherLampsReaching(pass.lighting.lights, center, radius, lamps);

                // Without the lamps behind a wall. The light with a shadow map (the flashlight) casts its own shadows.
                if (pass.lighting.isLightBlocked)
                {
                    int kept = 0;
                    for (int index = 0; index < lampCount; ++index)
                    {
                        const ShaderLight& lamp = pass.lighting.lights[static_cast<std::size_t>(lamps[index])];
                        const bool hasShadowMap = lamp.innerCosine.y > 0.5f;
                        if (hasShadowMap || !pass.lighting.isLightBlocked(center, glm::vec3(lamp.positionAndRange)))
                            lamps[kept++] = lamps[index];
                    }
                    lampCount = kept;
                }
                pass.hasLampList = true;
                pass.lamps = std::span<const int>(lamps).first(static_cast<std::size_t>(lampCount));
            }

            std::span<const glm::mat4> jointMatrices = model.restJointMatrices;
            if (pose != nullptr && pose->jointMatrices.size() == model.restJointMatrices.size())
                jointMatrices = pose->jointMatrices;

            // The pose goes to the video card once for the whole model, before its parts are drawn.
            const bool hasSkinnedParts = std::ranges::any_of(model.parts, &ModelPart::isSkinned);
            // The pose of the frame before, when the motion of the objects is written: the same number of joints, or the
            // pose of now.
            const bool writesMotion = pass.objectMotion != nullptr && previous != nullptr;
            std::span<const glm::mat4> previousJointMatrices = jointMatrices;
            if (writesMotion && previous->joints.size() == jointMatrices.size())
                previousJointMatrices = previous->joints;
            if (model.skeleton.has_value() && hasSkinnedParts)
            {
                pass.skinning.UploadPose(*model.skeleton, jointMatrices);
                if (writesMotion)
                    pass.skinning.UploadPreviousPose(*model.skeleton, previousJointMatrices);
            }

            // Where a part is in the model in a pose (joints): held by its joint, if it has one.
            const auto placePart = [&](const ModelPart& part, std::span<const glm::mat4> joints)
            {
                glm::mat4 partMatrix = part.transform;
                if (part.parentJoint.has_value() && *part.parentJoint < joints.size())
                {
                    // The adjustment is in meters, but the joint's space may be scaled (a model in other units):
                    // it is scaled into that space first, so a centimeter stays a centimeter.
                    const glm::mat4& joint = joints[*part.parentJoint];
                    glm::mat4 adjustment(1.0f);
                    if (pose != nullptr && pose->heldPartAdjustment != glm::mat4(1.0f))
                    {
                        const float scale = glm::length(glm::vec3(joint[0]));
                        adjustment = glm::scale(glm::mat4(1.0f), glm::vec3(1.0f / scale)) * pose->heldPartAdjustment *
                                     glm::scale(glm::mat4(1.0f), glm::vec3(scale));
                    }
                    partMatrix = model.skeletonTransform * joint * adjustment * part.transform;
                }

                for (const ModelPartOffset& partOffset : partOffsets)
                    if (partOffset.partName == part.name)
                        partMatrix = glm::translate(glm::mat4(1.0f), partOffset.offset) * partMatrix;
                return partMatrix;
            };

            for (const ModelPart& part : model.parts)
            {
                const glm::mat4 partMatrix = placePart(part, jointMatrices);
                const glm::mat4 previousPartMatrix =
                    writesMotion ? previous->placement * placePart(part, previousJointMatrices) : glm::mat4(1.0f);
                DrawMesh(pass, shader, part.material, part.mesh, placement * partMatrix,
                         part.isSkinned && model.skeleton.has_value(), false, windSway, windHeights,
                         writesMotion ? &previousPartMatrix : nullptr);
            }
        }
    }

    SystemShaders LoadSystemShaders(ShaderStore& shaders)
    {
        return SystemShaders{
            .wireframe = shaders.Load("Shaders/Wireframe"),
            .debugLines = shaders.Load("Shaders/DebugLines"),
            .sprites = shaders.Load("Shaders/Sprite"),
            .solidSprites = shaders.Load("Shaders/Sprite#SOLID"),
            .modelOutline = shaders.Load("Shaders/ModelOutline"),
            .fogWisps = shaders.Load("Shaders/FogWisp"),
            .gameUI = shaders.Load("Shaders/GameUI"),
            .weaponWheel = shaders.Load("Shaders/WeaponWheel"),
            .menuTitle = shaders.Load("Shaders/MenuTitle"),
            .menuFog = shaders.Load("Shaders/MenuFog"),
            .loadingFill = shaders.Load("Shaders/LoadingFill"),
            .pauseBackdrop = shaders.Load("Shaders/PauseBackdrop"),
            .present = shaders.Load("Shaders/Present"),
            .fxaa = shaders.Load("Shaders/Fxaa"),
            .fsrUpscale = shaders.Load("Shaders/FsrUpscale"),
            .fsrSharpen = shaders.Load("Shaders/FsrSharpen"),
            .sky = shaders.Load("Shaders/Sky"),
            .water = shaders.Load("Shaders/Water"),
            .shadowDepth = shaders.Load("Shaders/ShadowDepth"),
            .shadowDepthOpaque = shaders.Load("Shaders/ShadowDepth#OPAQUE"),
            .depthPrepassMotion = shaders.Load("Shaders/ShadowDepth#OPAQUE#MOTION"),
            .lit = shaders.Load("Shaders/Lit"),
            .litOpaque = shaders.Load("Shaders/Lit#OPAQUE"),
            .litLevel = shaders.Load("Shaders/Lit#OPAQUE#LIGHTMAPPED"),
        };
    }

    SceneLighting CalculateSceneLighting(const View& view, const RenderSettings& settings, const Sun& sun, const Fog& fog)
    {
        // A direction is turned by the view matrix like a position, without the move: w = 0 drops the translation, so
        // only the rotation of the camera is applied (the view matrix has no scale).
        const glm::vec3 towardsSunInView = glm::vec3(view.viewMatrix * glm::vec4(sun.towardsSun, 0.0f));

        return SceneLighting{
            .sunDirection = glm::normalize(towardsSunInView),
            .sunColor = sun.color * sun.intensity * settings.sunPreview,
            .ambientColor = glm::vec3(settings.ambientIntensity),
            .fog = Fog{
                .color = fog.color,
                .density = settings.isFogEnabled ? fog.density * settings.fogDensityScale : 0.0f,
                .heightFalloff = fog.heightFalloff,
                .baseHeight = fog.baseHeight,
            },
            .cameraHeight = view.position.y,
            .probeSunColor = sun.color * sun.intensity,
            // The view matrix takes the world into the coordinates of the camera; its inverse takes them back.
            .viewToWorld = glm::inverse(view.viewMatrix),
        };
    }

    glm::mat4 CalculateWeaponViewModelProjection(float verticalFOV, float aspectRatio)
    {
        return glm::perspective(verticalFOV, aspectRatio, WeaponViewModelNearPlane, WeaponViewModelFarPlane);
    }

    RenderStatistics DrawMeshes(const entt::registry& registry, const View& view, float interpolationFactor,
                                const RenderAssets& assets, const SystemShaders& systemShaders,
                                const RenderSettings& settings, const SceneLighting& lighting, SkinningBuffer& skinning,
                                const MeshSelection& selection)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("World and models");

        RenderStatistics statistics;
        BeginMeshPass(settings);

        const auto calculateDrawnTransform = [&](entt::entity entity)
        {
            return CalculateEntityDrawnTransform(registry, entity, interpolationFactor);
        };

        PassState state;
        const MeshPass pass{
            .assets = assets,
            .systemShaders = systemShaders,
            .settings = settings,
            .viewMatrix = view.viewMatrix,
            .projectionMatrix = view.projectionMatrix,
            .lighting = lighting,
            .statistics = statistics,
            .skinning = skinning,
            .state = state,
            .isShadowPass = selection.isDepthPrepass,
            .isDepthPrepass = selection.isDepthPrepass,
            .followsDepthPrepass = selection.followsDepthPrepass,
            .objectMotion = selection.isDepthPrepass ? selection.objectMotion : nullptr,
            .previousViewProjection = selection.previousViewProjection,
        };

        // An EnTT view (not to be confused with the camera View): all entities that have both components (const: this
        // system only reads them). each() calls the function for every such entity; because the function asks for the
        // entity as its first parameter, EnTT passes it too. Here it is needed to look for components that are not part
        // of the EnTT view (the previous transform, the draw offset).
        if (selection.onlyModels.empty())
        {
            PROFILE_ZONE_NAMED("Level and meshes");
            PROFILE_GPU_ZONE("Level and meshes");

            // Frustum culling: a mesh with a sphere around it that lies wholly outside the view (or farther than its draw
            // distance) is skipped. The spheres are in the world, so the meshes that have one do not move.
            const Frustum frustum = CalculateFrustum(view.projectionMatrix * view.viewMatrix);
            const auto meshEntities = registry.view<const Core::Transform, const MeshRenderer>();
            meshEntities.each([&](entt::entity entity, const Core::Transform&, const MeshRenderer& meshRenderer)
            {
                if (!selection.drawsSwayingMeshes && meshRenderer.windSway > 0.0f)
                    return;
                if (meshRenderer.boundsRadius > 0.0f)
                {
                    if (!IsSphereInFrustum(frustum, meshRenderer.boundsCenter, meshRenderer.boundsRadius))
                        return;
                    const float distance = glm::distance(view.position, meshRenderer.boundsCenter) - meshRenderer.boundsRadius;
                    if (meshRenderer.drawDistance > 0.0f && distance > meshRenderer.drawDistance)
                        return;
                    if (selection.maximumDistance > 0.0f && distance > selection.maximumDistance)
                        return;
                }
                const glm::mat4 modelMatrix = Core::CalculateModelMatrix(calculateDrawnTransform(entity));
                // Only what can move is tracked: what has no previous transform is where it always was.
                glm::mat4 previousModelMatrix = modelMatrix;
                if (pass.objectMotion != nullptr && registry.all_of<Core::PreviousTransform>(entity))
                    previousModelMatrix = pass.objectMotion->Track(entity, modelMatrix).placement;
                DrawMesh(pass, meshRenderer.shaderProgram, meshRenderer.material, meshRenderer.mesh, modelMatrix, false,
                         lighting.lightmap != nullptr, meshRenderer.windSway, glm::vec2(0.0f), &previousModelMatrix);
            });
        }

        // A model is drawn part by part (see DrawModel), in the pose its animation gives it, if it has one. One wholly
        // outside the view is skipped, like a mesh: a sphere around its box (the model is centered on its origin, see
        // ModelStore), a quarter larger for the limbs an animation stretches out.
        {
            PROFILE_ZONE_NAMED("Models");
            PROFILE_GPU_ZONE("Models");

            const Frustum frustum = CalculateFrustum(view.projectionMatrix * view.viewMatrix);
            const auto modelEntities = registry.view<const Core::Transform, const ModelRenderer>();
            modelEntities.each([&](entt::entity entity, const Core::Transform& transform, const ModelRenderer& modelRenderer)
            {
                if (!selection.onlyModels.empty() && !std::ranges::contains(selection.onlyModels, entity))
                    return;
                // What moves has a pose (a dog) or a transform of the last tick (a thing to pick up).
                if (!selection.drawsMovingModels && registry.any_of<ModelPose, Core::PreviousTransform>(entity))
                    return;
                const float distance = glm::distance(view.position, transform.position);
                if (modelRenderer.drawDistance > 0.0f && distance > modelRenderer.drawDistance)
                    return;
                if (selection.maximumDistance > 0.0f && distance > selection.maximumDistance)
                    return;
                const glm::mat4 entityMatrix = Core::CalculateModelMatrix(calculateDrawnTransform(entity));
                const Model& model = assets.models.Get(modelRenderer.model);
                constexpr float AnimationMargin = 1.25f;
                const float scale = std::max({glm::length(glm::vec3(entityMatrix[0])),
                                              glm::length(glm::vec3(entityMatrix[1])),
                                              glm::length(glm::vec3(entityMatrix[2]))});
                if (!IsSphereInFrustum(frustum, glm::vec3(entityMatrix[3]),
                                       glm::length(model.size) / 2.0f * scale * AnimationMargin))
                    return;
                // A model that moves or has a pose (a dog) is tracked; one that stands still is where it was.
                const ModelPose* pose = registry.try_get<ModelPose>(entity);
                ObjectMotion::Previous previous{.placement = entityMatrix, .joints = {}};
                if (pass.objectMotion != nullptr && (pose != nullptr || registry.all_of<Core::PreviousTransform>(entity)))
                    previous = pass.objectMotion->Track(entity, entityMatrix,
                                                        pose != nullptr ? std::span<const glm::mat4>(pose->jointMatrices)
                                                                        : std::span<const glm::mat4>());
                DrawModel(pass, model, modelRenderer.shaderProgram, entityMatrix, pose, {}, modelRenderer.windSway,
                          pass.objectMotion != nullptr ? &previous : nullptr);
            });
        }

        FlushBatch(state);
        EndMeshPass();
        // What is drawn next tests and writes its depth as usual.
        if (selection.followsDepthPrepass)
        {
            glDepthFunc(GL_LESS);
            glDepthMask(GL_TRUE);
        }

        return statistics;
    }

    RenderStatistics DrawDepthPrepass(const entt::registry& registry, const View& view, float interpolationFactor,
                                      const RenderAssets& assets, const SystemShaders& systemShaders,
                                      const RenderSettings& settings, const SceneLighting& lighting,
                                      SkinningBuffer& skinning, ObjectMotion* objectMotion,
                                      const glm::mat4& previousViewProjection)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Depth prepass");

        // The same choice of meshes and models as the lit pass, by DrawMeshes itself, with the shadow depth shader. The
        // colors are not written: the shader of the depth writes a color of the light that glass lets through, which
        // would blacken the scene. The faces seen by the camera only, no offset, as the lit pass draws them.
        // With the motion of the objects the colors are written, but only into the picture of the motion (the framebuffer
        // draws into nothing else then, see SceneFramebuffer::BeginObjectMotion).
        const GLboolean writesColor = objectMotion != nullptr ? GL_TRUE : GL_FALSE;
        glColorMask(writesColor, writesColor, writesColor, writesColor);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glDisable(GL_POLYGON_OFFSET_FILL);
        const RenderStatistics statistics = DrawMeshes(registry, view, interpolationFactor, assets, systemShaders,
                                                       settings, lighting, skinning,
                                                       {.isDepthPrepass = true,
                                                        .objectMotion = objectMotion,
                                                        .previousViewProjection = previousViewProjection});
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        return statistics;
    }

    namespace
    {
        // Draws the depth of what casters asks for, seen through viewMatrix and projectionMatrix (see DrawShadowCasters and
        // DrawSceneDepth); lightPosition is where the draw distances of the grass are measured from.
        RenderStatistics DrawDepth(const entt::registry& registry, const glm::mat4& viewMatrix,
                                   const glm::mat4& projectionMatrix, const glm::vec3& lightPosition,
                                   float interpolationFactor, const RenderAssets& assets,
                                   const SystemShaders& systemShaders, const RenderSettings& settings,
                                   const SceneLighting& lighting, SkinningBuffer& skinning, ShadowCasters casters)
        {
            RenderStatistics statistics;

            // Both sides of every face (no culling): the grass and the leaves of a model are single sheets. A slope-scaled
            // depth offset pushes every depth written a little away from the light, more on faces seen at a grazing angle:
            // without it a lit surface, compared with its own depth in the map, would shade itself in stripes ("shadow
            // acne"), the depths of the map being rounded to its texels.
            // The depth of the scene for the camera is not compared with itself: it wants the depth as it is, and only the
            // faces the camera sees, as DrawMeshes draws them.
            const bool isSceneDepth = casters == ShadowCasters::SceneDepth || casters == ShadowCasters::SceneCutOuts;
            glEnable(GL_DEPTH_TEST);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            if (isSceneDepth)
            {
                glEnable(GL_CULL_FACE);
                glDisable(GL_POLYGON_OFFSET_FILL);
            }
            else
            {
                glDisable(GL_CULL_FACE);
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(1.5f, 2.0f);
            }

            PassState state;
            const MeshPass pass{
                .assets = assets,
                .systemShaders = systemShaders,
                .settings = settings,
                .viewMatrix = viewMatrix,
                .projectionMatrix = projectionMatrix,
                .lighting = lighting,
                .statistics = statistics,
                .skinning = skinning,
                .state = state,
                .isShadowPass = true,
                .glassClarity = casters == ShadowCasters::StainedGlass ? GlassClarity : 0.0f,
                .isCutOutsOnly = casters == ShadowCasters::SceneCutOuts,
            };

            // Only what may lie in the cone of the light (see DrawMeshes), and the grass only within its draw distance of the
            // light, as of the eyes.
            const Frustum frustum = CalculateFrustum(projectionMatrix * viewMatrix);
            const auto meshEntities = registry.view<const Core::Transform, const MeshRenderer>();
            meshEntities.each([&](entt::entity entity, const Core::Transform&, const MeshRenderer& meshRenderer)
            {
                // The grass sways (windSway): it never throws a static shadow; glass only into its own pass.
                const bool isGlass = meshRenderer.material.transmission > 0.0f;
                if (casters == ShadowCasters::MovingModels ||
                    (casters == ShadowCasters::StaticLevel && (isGlass || meshRenderer.windSway > 0.0f)) ||
                    (casters == ShadowCasters::StainedGlass && !isGlass))
                    return;
                if (meshRenderer.boundsRadius > 0.0f)
                {
                    if (!IsSphereInFrustum(frustum, meshRenderer.boundsCenter, meshRenderer.boundsRadius))
                        return;
                    const float distance = glm::distance(lightPosition, meshRenderer.boundsCenter) - meshRenderer.boundsRadius;
                    if (meshRenderer.drawDistance > 0.0f && distance > meshRenderer.drawDistance)
                        return;
                }
                const glm::mat4 modelMatrix =
                    Core::CalculateModelMatrix(CalculateEntityDrawnTransform(registry, entity, interpolationFactor));
                DrawMesh(pass, meshRenderer.shaderProgram, meshRenderer.material, meshRenderer.mesh, modelMatrix, false, false,
                         meshRenderer.windSway);
            });

            const auto modelEntities = registry.view<const Core::Transform, const ModelRenderer>();
            modelEntities.each([&](entt::entity entity, const Core::Transform& transform, const ModelRenderer& modelRenderer)
            {
                if ((casters == ShadowCasters::MovingModels && modelRenderer.hasBakedShadow) ||
                    (casters == ShadowCasters::StaticLevel && !modelRenderer.hasBakedShadow) ||
                    casters == ShadowCasters::StainedGlass)
                    return;
                // Beyond its draw distance, as for the eyes; the shadow of the whole level (for the light shafts) keeps it.
                if (casters != ShadowCasters::StaticLevel && modelRenderer.drawDistance > 0.0f &&
                    glm::distance(lightPosition, transform.position) > modelRenderer.drawDistance)
                    return;
                const glm::mat4 entityMatrix =
                    Core::CalculateModelMatrix(CalculateEntityDrawnTransform(registry, entity, interpolationFactor));
                DrawModel(pass, assets.models.Get(modelRenderer.model), modelRenderer.shaderProgram, entityMatrix,
                          registry.try_get<ModelPose>(entity), {}, modelRenderer.windSway);
            });

            FlushBatch(state);
            glDisable(GL_POLYGON_OFFSET_FILL);
            glEnable(GL_CULL_FACE);

            return statistics;
        }
    }

    RenderStatistics DrawShadowCasters(const entt::registry& registry, const glm::mat4& shadowMatrix,
                                       const glm::vec3& lightPosition, float interpolationFactor,
                                       const RenderAssets& assets, const SystemShaders& systemShaders,
                                       const RenderSettings& settings, const SceneLighting& lighting,
                                       SkinningBuffer& skinning, ShadowCasters casters)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Shadow map");

        // The whole matrix of the light is the view; the projection is in it already.
        return DrawDepth(registry, shadowMatrix, glm::mat4(1.0f), lightPosition, interpolationFactor, assets,
                         systemShaders, settings, lighting, skinning, casters);
    }

    RenderStatistics DrawSceneDepth(const entt::registry& registry, const View& view, float interpolationFactor,
                                    const RenderAssets& assets, const SystemShaders& systemShaders,
                                    const RenderSettings& settings, const SceneLighting& lighting, SkinningBuffer& skinning,
                                    bool isCutOutsOnly)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Scene depth");

        // The view and the projection apart, as DrawMeshes gives them to Lit.vert.
        return DrawDepth(registry, view.viewMatrix, view.projectionMatrix, view.position, interpolationFactor, assets,
                         systemShaders, settings, lighting, skinning,
                         isCutOutsOnly ? ShadowCasters::SceneCutOuts : ShadowCasters::SceneDepth);
    }

    RenderStatistics DrawWeaponViewModel(ModelHandle model, const glm::mat4& eyeSpaceMatrix, float verticalFOV,
                                         float aspectRatio, const RenderAssets& assets, ShaderHandle shader,
                                         const SystemShaders& systemShaders, const RenderSettings& settings,
                                         const SceneLighting& lighting, SkinningBuffer& skinning,
                                         std::span<const ModelPartOffset> partOffsets,
                                         const ModelPose* pose, bool clearsDepth, const View* worldView,
                                         bool drawsDepthOnly, const glm::vec2& screenShift, ObjectMotion* objectMotion,
                                         entt::entity motionKey)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Weapon in the hands");

        RenderStatistics statistics;

        // What the world drew into the depth buffer is forgotten: the weapon is drawn over everything, so it never goes
        // into a wall however close the player stands to it. Its own depth still sorts its parts among themselves.
        if (clearsDepth && objectMotion == nullptr)
            ClearDepth();
        BeginMeshPass(settings);
        // The motion is drawn over the depth of the weapon just drawn, exactly on its pixels (the same positions, see
        // invariant in ShadowDepth.vert), without changing it.
        if (objectMotion != nullptr)
        {
            glDepthFunc(GL_LEQUAL);
            glDepthMask(GL_FALSE);
        }
        // Only the depth: the faces as they are (no wireframe), not pushed away as in a shadow map (see DrawDepth), both
        // sides of them (seen from a light, the inside of a sleeve is the side the light falls on).
        if (drawsDepthOnly && objectMotion == nullptr)
        {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            glDisable(GL_POLYGON_OFFSET_FILL);
            glDisable(GL_CULL_FACE);
        }

        // The weapon is placed relative to the eyes, so no view matrix is needed (the identity: the eyes are at the
        // origin, looking along -Z). Its projection has its own field of view: a wider field of view of the world does
        // not stretch the weapon. The aspect ratio is that of the window, so the weapon is not squeezed either.
        // Where the weapon was a frame ago, seen by its projection without the jitter: relative to the eyes, so the turns
        // of the camera do not move it.
        const glm::mat4 unjitteredProjection = CalculateWeaponViewModelProjection(verticalFOV, aspectRatio);
        ObjectMotion::Previous previous{.placement = eyeSpaceMatrix, .joints = {}};
        if (objectMotion != nullptr)
            previous = objectMotion->Track(motionKey, eyeSpaceMatrix,
                                           pose != nullptr ? std::span<const glm::mat4>(pose->jointMatrices)
                                                           : std::span<const glm::mat4>());

        PassState state;
        const MeshPass pass{
            .assets = assets,
            .systemShaders = systemShaders,
            .settings = settings,
            .viewMatrix = worldView != nullptr ? worldView->viewMatrix : glm::mat4(1.0f),
            // Shifted like the world under temporal anti-aliasing (see TemporalAntiAliasing::JitterProjection), so its
            // edges are smoothed as well.
            .projectionMatrix = worldView != nullptr
                                    ? worldView->projectionMatrix
                                    : TemporalAntiAliasing::JitterProjection(
                                          unjitteredProjection, screenShift),
            .lighting = lighting,
            .statistics = statistics,
            .skinning = skinning,
            .state = state,
            .isShadowPass = drawsDepthOnly || objectMotion != nullptr,
            .objectMotion = objectMotion,
            .previousViewProjection = unjitteredProjection,
        };

        // A moved part (the pump) is shifted in the coordinates of the model, before the model is placed at the eyes.
        DrawModel(pass, assets.models.Get(model), shader, eyeSpaceMatrix, pose, partOffsets, 0.0f,
                  objectMotion != nullptr ? &previous : nullptr);

        FlushBatch(state);
        if (objectMotion != nullptr)
        {
            glDepthFunc(GL_LESS);
            glDepthMask(GL_TRUE);
        }
        EndMeshPass();

        return statistics;
    }
}
