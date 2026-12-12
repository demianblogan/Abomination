#include "Renderer/Water.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/FogVolume.h"
#include "Renderer/LightProbeVolume.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/ReflectionProbes.h"

#include <glad/gl.h>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

#include <utility>

namespace Abomination::Renderer
{
    WaterRenderer::WaterRenderer(WaterRenderer&& other) noexcept
        : m_colorCopyID(std::exchange(other.m_colorCopyID, 0))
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
            m_depthCopyID = std::exchange(other.m_depthCopyID, 0);
            m_width = std::exchange(other.m_width, 0);
            m_height = std::exchange(other.m_height, 0);
        }
        return *this;
    }

    WaterRenderer::~WaterRenderer()
    {
        Release();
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

    RenderStatistics WaterRenderer::Draw(const entt::registry& registry, const View& view, const RenderAssets& assets,
                                         const SystemShaders& systemShaders, const SceneLighting& lighting,
                                         const SceneFramebuffer& scene, float time)
    {
        PROFILE_ZONE();
        RenderStatistics statistics;
        const auto surfaces = registry.view<const WaterSurface>();
        if (surfaces.begin() == surfaces.end())
            return statistics;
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

        glBindTextureUnit(WaterSceneColorTextureUnit, m_colorCopyID);
        glBindTextureUnit(WaterSceneDepthTextureUnit, m_depthCopyID);
        for (const auto [entity, surface] : surfaces.each())
        {
            assets.textures.Get(surface.normals).Bind(WaterNormalsTextureUnit);
            assets.textures.Get(surface.color).Bind(WaterColorTextureUnit);
            surface.shoreDistances.Bind(WaterShoreTextureUnit);
            program.SetUniform(WaterShoreCornerUniform, surface.shoreCorner);
            program.SetUniform(WaterShoreSizeUniform, surface.shoreSize);
            const Mesh& mesh = assets.meshes.Get(surface.mesh);
            mesh.Draw();
            ++statistics.drawCallCount;
            statistics.triangleCount += static_cast<int>(mesh.GetIndexCount() / 3);
        }
        return statistics;
    }
}
