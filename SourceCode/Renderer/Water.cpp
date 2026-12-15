#include "Renderer/Water.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/Camera/Frustum.h"
#include "Renderer/FogVolume.h"
#include "Renderer/LightProbeVolume.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/ReflectionProbes.h"

#include <glad/gl.h>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

#include <utility>

namespace Abomination::Renderer
{
    WaterRenderer::WaterRenderer(WaterRenderer&& other) noexcept
        : m_colorCopyID(std::exchange(other.m_colorCopyID, 0))
        , m_seenQueryID(std::exchange(other.m_seenQueryID, 0))
        , m_isQueryPending(std::exchange(other.m_isQueryPending, false))
        , m_wasSeen(other.m_wasSeen)
        , m_depthCopyID(std::exchange(other.m_depthCopyID, 0))
        , m_width(std::exchange(other.m_width, 0))
        , m_height(std::exchange(other.m_height, 0))
    {}

    WaterRenderer& WaterRenderer::operator=(WaterRenderer&& other) noexcept
    {
        if (this != &other)
        {
            Release();
            m_colorCopyID = std::exchange(other.m_colorCopyID, 0);
            if (m_seenQueryID != 0)
                glDeleteQueries(1, &m_seenQueryID);
            m_seenQueryID = std::exchange(other.m_seenQueryID, 0);
            m_isQueryPending = std::exchange(other.m_isQueryPending, false);
            m_wasSeen = other.m_wasSeen;
            m_depthCopyID = std::exchange(other.m_depthCopyID, 0);
            m_width = std::exchange(other.m_width, 0);
            m_height = std::exchange(other.m_height, 0);
        }
        return *this;
    }

    WaterRenderer::~WaterRenderer()
    {
        Release();
        if (m_seenQueryID != 0)
            glDeleteQueries(1, &m_seenQueryID);
    }

    void WaterRenderer::Release() noexcept
    {
        if (m_colorCopyID != 0)
            glDeleteTextures(1, &m_colorCopyID);
        if (m_depthCopyID != 0)
            glDeleteTextures(1, &m_depthCopyID);
        m_colorCopyID = 0;
        m_depthCopyID = 0;
    }

    namespace
    {
        // Whether the box of any water surface is in the view: seen from above the box of its shores (east and north,
        // see WaterSurface::shoreCorner), half a meter up and down round its height (the waves).
        bool IsAnyWaterInView(const entt::registry& registry, const View& view)
        {
            const Frustum frustum = CalculateFrustum(view.projectionMatrix * view.viewMatrix);
            for (const auto [entity, surface] : registry.view<const WaterSurface>().each())
            {
                // North is -z in the world.
                const glm::vec2 low = surface.shoreCorner;
                const glm::vec2 high = surface.shoreCorner + surface.shoreSize;
                if (IsBoxInFrustum(frustum, glm::vec3(low.x, surface.height - 0.5f, -high.y),
                                   glm::vec3(high.x, surface.height + 0.5f, -low.y)))
                    return true;
            }
            return false;
        }

        // Which way the eyes look, in the world: the camera looks along its -z, the third row of the view matrix (the
        // rows of its rotation are the axes of the camera).
        glm::vec3 GetForward(const View& view)
        {
            return -glm::vec3(view.viewMatrix[0][2], view.viewMatrix[1][2], view.viewMatrix[2][2]);
        }
    }

    bool WaterRenderer::ShouldDrawReflection(const entt::registry& registry, const View& view) const
    {
        if (!IsAnyWaterInView(registry, view))
            return false;
        if (m_wasSeen)
            return true;
        // cos 2 degrees = 0.99939; 10 cm.
        const bool hasTurned = glm::dot(GetForward(view), m_answerForward) < 0.99939f;
        const bool hasMoved = glm::distance(view.position, m_answerPosition) > 0.1f;
        return hasTurned || hasMoved;
    }

    RenderStatistics WaterRenderer::Draw(const entt::registry& registry, const View& view, const RenderAssets& assets,
                                         const SystemShaders& systemShaders, const SceneLighting& lighting,
                                         const SceneFramebuffer& scene, float time,
                                         const PlanarReflection* reflection, const LevelSunShadow* levelSunShadow)
    {
        PROFILE_ZONE();
        RenderStatistics statistics;
        const auto surfaces = registry.view<const WaterSurface>();
        if (surfaces.begin() == surfaces.end())
        {
            m_wasSeen = false;
            return statistics;
        }

        // The answer of the query of an earlier frame, if the GPU has it by now (asking for it before would wait).
        if (m_isQueryPending)
        {
            GLint isAvailable = GL_FALSE;
            glGetQueryObjectiv(m_seenQueryID, GL_QUERY_RESULT_AVAILABLE, &isAvailable);
            if (isAvailable == GL_TRUE)
            {
                GLint anySeen = GL_FALSE;
                glGetQueryObjectiv(m_seenQueryID, GL_QUERY_RESULT, &anySeen);
                m_wasSeen = anySeen == GL_TRUE;
                m_answerPosition = m_queryPosition;
                m_answerForward = m_queryForward;
                m_isQueryPending = false;
            }
        }
        if (m_seenQueryID == 0)
            glCreateQueries(GL_ANY_SAMPLES_PASSED, 1, &m_seenQueryID);
        PROFILE_GPU_ZONE("Water");

        // The copies of the scene, of its size and formats (see GLFramebuffer::Create). The colors are read smoothly
        // (the bed shifted by the ripples by a part of a pixel), the depths as they are.
        if (m_width != scene.GetWidth() || m_height != scene.GetHeight())
        {
            Release();
            m_width = scene.GetWidth();
            m_height = scene.GetHeight();
            glCreateTextures(GL_TEXTURE_2D, 1, &m_colorCopyID);
            glTextureStorage2D(m_colorCopyID, 1, GL_RGBA16F, m_width, m_height);
            glTextureParameteri(m_colorCopyID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTextureParameteri(m_colorCopyID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTextureParameteri(m_colorCopyID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(m_colorCopyID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glObjectLabel(GL_TEXTURE, m_colorCopyID, -1, "Water: scene colors");
            glCreateTextures(GL_TEXTURE_2D, 1, &m_depthCopyID);
            glTextureStorage2D(m_depthCopyID, 1, GL_DEPTH_COMPONENT32F, m_width, m_height);
            glTextureParameteri(m_depthCopyID, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(m_depthCopyID, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(m_depthCopyID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(m_depthCopyID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glObjectLabel(GL_TEXTURE, m_depthCopyID, -1, "Water: scene depths");
        }
        scene.CopyTo(m_colorCopyID, m_depthCopyID);

        const GLShaderProgram& program = assets.shaders.Get(systemShaders.water);
        program.Use();
        program.SetUniform(WaterViewUniform, view.viewMatrix);
        program.SetUniform(WaterProjectionUniform, view.projectionMatrix);
        program.SetUniform(WaterTimeUniform, time);
        program.SetUniform(WaterInverseProjectionUniform, glm::inverse(view.projectionMatrix));
        program.SetUniform(WaterInverseScreenSizeUniform, lighting.inverseScreenSize);

        // The lighting has its directions in the axes of the camera: w = 0 turns a direction back without the move, w = 1
        // turns the eyes (the origin of the camera) into their place in the world.
        program.SetUniform(WaterSunDirectionUniform, glm::vec3(lighting.viewToWorld * glm::vec4(lighting.sunDirection, 0.0f)));
        program.SetUniform(WaterSunColorUniform, lighting.sunColor);
        program.SetUniform(WaterCameraPositionUniform, glm::vec3(lighting.viewToWorld * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)));

        program.SetUniform(WaterFogColorUniform, lighting.fog.color);
        program.SetUniform(WaterFogDensityUniform, lighting.fog.density);
        program.SetUniform(WaterFogHeightFalloffUniform, lighting.fog.heightFalloff);
        program.SetUniform(WaterFogBaseHeightUniform, lighting.fog.baseHeight);
        program.SetUniform(WaterCameraHeightUniform, lighting.cameraHeight);
        if (lighting.fogVolume != nullptr)
            lighting.fogVolume->Bind(FogVolumeTextureUnit);
        program.SetUniform(WaterHasFogVolumeUniform, lighting.fogVolume != nullptr);
        program.SetUniform(WaterFogVolumeDepthsUniform, glm::vec2(FogVolume::NearDepth, FogVolume::FarDepth));

        program.SetUniform(WaterHasProbesUniform, lighting.probes != nullptr);
        program.SetUniform(WaterProbeSunColorUniform, lighting.probeSunColor);
        if (lighting.probes != nullptr)
        {
            lighting.probes->red.Bind(ProbeRedTextureUnit);
            lighting.probes->green.Bind(ProbeGreenTextureUnit);
            lighting.probes->blue.Bind(ProbeBlueTextureUnit);
            lighting.probes->sun.Bind(ProbeSunTextureUnit);
            SetProbeGridUniforms(program, *lighting.probes,
                                 {.corner = WaterProbeCornerUniform, .scale = WaterProbeScaleUniform,
                                  .coarseCorner = WaterProbeCoarseCornerUniform,
                                  .coarseScale = WaterProbeCoarseScaleUniform, .fineSize = WaterProbeFineSizeUniform,
                                  .coarseSize = WaterProbeCoarseSizeUniform});
        }

        const bool hasReflections = lighting.reflections != nullptr && lighting.reflections->IsCaptured();
        if (hasReflections)
            lighting.reflections->Bind(ReflectionProbesTextureUnit, ReflectionProbesStorageBinding);
        program.SetUniform(WaterReflectionProbeCountUniform, hasReflections ? lighting.reflections->GetCount() : 0);

        const bool hasLevelSunShadow = levelSunShadow != nullptr && levelSunShadow->IsDrawn();
        if (hasLevelSunShadow)
        {
            levelSunShadow->Bind(LevelSunDepthTextureUnit, LevelGlassColorTextureUnit, LevelGlassDepthTextureUnit);
            program.SetUniform(WaterWorldToLevelSunUniform, levelSunShadow->GetWorldToTexture());
        }
        program.SetUniform(WaterHasLevelSunShadowUniform, hasLevelSunShadow);

        glBindTextureUnit(WaterSceneColorTextureUnit, m_colorCopyID);
        program.SetUniform(WaterHasPlanarReflectionUniform, reflection != nullptr);
        if (reflection != nullptr)
            reflection->BindColorTexture(WaterPlanarReflectionTextureUnit);
        const bool startsQuery = !m_isQueryPending;
        if (startsQuery)
        {
            m_queryPosition = view.position;
            m_queryForward = GetForward(view);
            glBeginQuery(GL_ANY_SAMPLES_PASSED, m_seenQueryID);
        }
        glBindTextureUnit(WaterSceneDepthTextureUnit, m_depthCopyID);
        for (const auto [entity, surface] : surfaces.each())
        {
            assets.textures.Get(surface.normals).Bind(WaterNormalsTextureUnit);
            assets.textures.Get(surface.color).Bind(WaterColorTextureUnit);
            surface.shoreDistances.Bind(WaterShoreTextureUnit);
            surface.cover.Bind(WaterCoverTextureUnit);
            program.SetUniform(WaterShoreCornerUniform, surface.shoreCorner);
            program.SetUniform(WaterShoreSizeUniform, surface.shoreSize);
            const Mesh& mesh = assets.meshes.Get(surface.mesh);
            mesh.Draw();
            ++statistics.drawCallCount;
            statistics.triangleCount += static_cast<int>(mesh.GetIndexCount() / 3);
        }
        if (startsQuery)
        {
            glEndQuery(GL_ANY_SAMPLES_PASSED);
            m_isQueryPending = true;
        }
        return statistics;
    }
}
