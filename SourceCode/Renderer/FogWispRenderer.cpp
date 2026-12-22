#include "Renderer/FogWispRenderer.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/FogVolume.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>

#include <algorithm>

namespace Abomination::Renderer
{
    namespace
    {
        // A box: 12 triangles (see FogWisp.vert).
        constexpr GLsizei VerticesPerBox = 36;
    }

    FogWispRenderer::FogWispRenderer()
        : m_wispBuffer(GLBuffer::CreateDynamic(MaximumWispCount * sizeof(FogWispVolume)))
    {}

    int FogWispRenderer::Draw(std::span<const FogWispVolume> wisps, const View& view, const SceneFramebuffer& scene,
                              int sceneWidth, int sceneHeight, const GLShaderProgram& program, const GLTexture& noise,
                              const Fog& fog, float brightness, const GLTexture* fogVolume, float windTime)
    {
        // Without fog in the map the wisps have no color.
        if (wisps.empty() || fog.density <= 0.0f)
            return 0;

        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Fog wisps");

        // The last ones are the nearest: they stay when there are too many.
        wisps = wisps.last(std::min(wisps.size(), MaximumWispCount));
        m_wispBuffer.Update(std::as_bytes(wisps));
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, FogWispsStorageBinding, m_wispBuffer.GetID());

        m_sceneDepth.Capture(scene, sceneWidth, sceneHeight);
        m_sceneDepth.Bind(FogWispSceneDepthTextureUnit);
        noise.Bind(FogWispNoiseTextureUnit);

        program.Use();
        program.SetUniform(ViewUniform, view.viewMatrix);
        program.SetUniform(ProjectionUniform, view.projectionMatrix);
        program.SetUniform(FogWispColorUniform, fog.color);
        program.SetUniform(FogWispCameraPositionUniform, view.position);
        program.SetUniform(FogWispHasFogVolumeUniform, fogVolume != nullptr);
        if (fogVolume != nullptr)
            fogVolume->Bind(FogVolumeTextureUnit);
        program.SetUniform(FogWispInverseScreenSizeUniform,
                           1.0f / glm::vec2(static_cast<float>(sceneWidth), static_cast<float>(sceneHeight)));
        program.SetUniform(FogWispFogVolumeDepthsUniform, glm::vec2(FogVolume::NearDepth, FogVolume::FarDepth));
        program.SetUniform(FogWispWindTimeUniform, windTime);
        program.SetUniform(FogWispBrightnessUniform, brightness);

        // The far sides of the boxes, whatever stands in front of them: the shader itself stops at the depth of the scene.
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glCullFace(GL_FRONT);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        m_vertexArray.Bind();
        glDrawArraysInstanced(GL_TRIANGLES, 0, VerticesPerBox, static_cast<GLsizei>(wisps.size()));

        // Back to the states the rest of the renderer expects.
        glDisable(GL_BLEND);
        glCullFace(GL_BACK);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        return 1;
    }
}
