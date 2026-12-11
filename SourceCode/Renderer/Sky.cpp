#include "Renderer/Sky.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Renderer/ColorSpace.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>

namespace Abomination::Renderer
{
    RenderStatistics DrawSky(const entt::registry& registry, const View& view, const RenderAssets& assets,
                             const SystemShaders& systemShaders, const RenderSettings& settings, const Clouds* clouds,
                             const Sun& sun, const Fog& fog)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Sky");

        RenderStatistics statistics;
        const bool isWireframe = settings.isWireframeEnabled;
        const GLShaderProgram& program = assets.shaders.Get(isWireframe ? systemShaders.wireframe : systemShaders.sky);

        // The same states as the meshes of the world (see BeginMeshPass): depth test, back faces culled.
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glPolygonMode(GL_FRONT_AND_BACK, isWireframe ? GL_LINE : GL_FILL);

        program.Use();
        program.SetUniform(ViewUniform, view.viewMatrix);
        program.SetUniform(ProjectionUniform, view.projectionMatrix);
        if (isWireframe)
        {
            program.SetUniform(IsSkinnedUniform, false);
        }
        else
        {
            program.SetUniform(SkyCameraPositionUniform, view.position);
            program.SetUniform(SkySunDirectionUniform, sun.towardsSun);
            program.SetUniform(SkySunColorUniform, sun.color * sun.intensity);
            program.SetUniform(SkyHorizonColorUniform, fog.color);
            program.SetUniform(SkyTopColorUniform, ConvertSRGBToLinear(SkyTopColorSRGB));

            // Without the clouds the sampler of their map stays unbound: the shader does not read it then.
            const bool hasClouds = clouds != nullptr && clouds->IsReady();
            program.SetUniform(SkyHasCloudsUniform, hasClouds);
            if (hasClouds)
                clouds->GetMap().Bind(SkyCloudMapTextureUnit);
        }

        for (const auto [entity, transform, sky] : registry.view<const Core::Transform, const SkySurface>().each())
        {
            program.SetUniform(ModelUniform, Core::CalculateModelMatrix(transform));
            const Mesh& mesh = assets.meshes.Get(sky.mesh);
            mesh.Draw();

            ++statistics.drawCallCount;
            statistics.triangleCount += static_cast<int>(mesh.GetIndexCount() / 3);
        }

        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        return statistics;
    }
}
