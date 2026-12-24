#include "Renderer/ModelOutline.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Core/Scene/TransformInterpolation.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/Camera/Frustum.h"
#include "Renderer/ColorSpace.h"
#include "Renderer/ModelRenderer.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/RenderSystem.h"

#include <glad/gl.h>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace Abomination::Renderer
{
    namespace
    {
        // Where the copies are moved, in widths of the line: a circle of 8 (the corners at 45 degrees, no farther than the
        // sides, so the line is as wide everywhere).
        constexpr float Diagonal = 0.70710678f;
        constexpr std::array<glm::vec2, 8> Directions = {
            glm::vec2(1.0f, 0.0f),         glm::vec2(-1.0f, 0.0f),
            glm::vec2(0.0f, 1.0f),         glm::vec2(0.0f, -1.0f),
            glm::vec2(Diagonal, Diagonal), glm::vec2(-Diagonal, Diagonal),
            glm::vec2(Diagonal, -Diagonal), glm::vec2(-Diagonal, -Diagonal),
        };
    }

    float CalculateModelOutlineWidth(float distance, float sceneHeight)
    {
        const float thinning = (ModelOutlineLongestDistance - distance) /
                               (ModelOutlineLongestDistance - ModelOutlineThinningDistance);
        return ModelOutlineWidth * sceneHeight / 1080.0f * std::clamp(thinning, 0.0f, 1.0f);
    }

    int DrawModelOutlines(const entt::registry& registry, const View& view, float interpolationFactor,
                          const RenderAssets& assets, const GLShaderProgram& program, const glm::vec2& sceneSize,
                          const ScreenExposure& exposureToCancel)
    {
        PROFILE_ZONE();

        const auto entities = registry.view<const Core::Transform, const ModelRenderer, const ModelOutline>();
        if (entities.begin() == entities.end())
            return 0;
        PROFILE_GPU_ZONE("Model outlines");

        program.Use();
        program.SetUniform(ViewUniform, view.viewMatrix);
        program.SetUniform(ProjectionUniform, view.projectionMatrix);
        program.SetUniform(ModelOutlineExposureToCancelUniform, exposureToCancel.multiplier);
        program.SetUniform(ModelOutlineCancelsEyeAdaptationUniform, exposureToCancel.usesEyeAdaptation);

        // Tested against the depth of the scene, but not written into it. Every face, for the copies are only shapes.
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);

        int drawCallCount = 0;
        const Frustum frustum = CalculateFrustum(view.projectionMatrix * view.viewMatrix);
        for (const auto [entity, transform, modelRenderer, outline] : entities.each())
        {
            const glm::mat4 placement =
                Core::CalculateModelMatrix(Core::CalculateDrawnTransform(registry, entity, interpolationFactor));
            const Model& model = assets.models.Get(modelRenderer.model);
            const glm::vec3 center(placement[3]);
            const float scale = std::max({glm::length(glm::vec3(placement[0])), glm::length(glm::vec3(placement[1])),
                                          glm::length(glm::vec3(placement[2]))});
            const float radius = glm::length(model.size) / 2.0f * scale;
            const float width = CalculateModelOutlineWidth(glm::distance(view.position, center), sceneSize.y);
            if (width <= 0.0f || !IsSphereInFrustum(frustum, center, radius))
                continue;

            // How deep the back of the model is: every copy is flattened onto that depth. From the box around the model,
            // whose three sides reach away from the eyes each by a part of its length; a sphere would reach farther, and
            // the floor under the model would hide the lower part of the line.
            const glm::mat4 modelToView = view.viewMatrix * placement;
            float backDepth = -modelToView[3].z + 0.01f;
            for (int axis = 0; axis < 3; ++axis)
                backDepth += std::abs(modelToView[axis].z) * model.size[axis] / 2.0f;
            program.SetUniform(ModelOutlineDepthUniform, backDepth);
            program.SetUniform(ModelOutlineColorUniform, ConvertSRGBToLinear(outline.color));
            for (const ModelPart& part : model.parts)
            {
                const Mesh& mesh = assets.meshes.Get(part.mesh);
                program.SetUniform(ModelUniform, placement * part.transform);
                for (const glm::vec2& direction : Directions)
                {
                    // The screen is 2 wide and high in the coordinates the vertices are placed in (-1..1).
                    program.SetUniform(ModelOutlineShiftUniform, direction * width * 2.0f / sceneSize);
                    mesh.Draw();
                    ++drawCallCount;
                }
            }
        }

        // Back to the states the rest of the renderer expects.
        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        return drawCallCount;
    }
}
