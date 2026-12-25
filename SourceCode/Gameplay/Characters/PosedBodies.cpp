#include "Gameplay/Characters/PosedBodies.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Renderer/Animation/SkeletonPose.h"
#include "Renderer/Assets/ModelStore.h"
#include "Renderer/ModelPose.h"
#include "Renderer/ModelRenderer.h"
#include "Renderer/RenderSystem.h"

#include <algorithm>
#include <utility>

namespace Abomination::Gameplay
{
    PosedBodies::PosedBodies(const entt::registry& registry, const Renderer::ModelStore& models)
        : m_registry(registry)
        , m_models(models)
    {}

    const PosedBodies::Skin* PosedBodies::FindSkin(entt::entity entity)
    {
        if (const auto known = std::ranges::find(m_skins, entity, &Skin::entity); known != m_skins.end())
            return &*known;

        const auto* renderer = m_registry.try_get<Renderer::ModelRenderer>(entity);
        if (renderer == nullptr)
            return nullptr;
        const Renderer::Model& model = m_models.Get(renderer->model);
        if (model.body.positions.empty() || !model.skeleton.has_value())
            return nullptr;

        PROFILE_ZONE();
        const auto* pose = m_registry.try_get<Renderer::ModelPose>(entity);
        const bool isPosed = pose != nullptr && pose->jointMatrices.size() == model.restJointMatrices.size();
        std::vector<glm::mat4> skinning;
        Renderer::CalculateSkinningMatrices(*model.skeleton, isPosed ? pose->jointMatrices : model.restJointMatrices,
                                            skinning);
        const glm::mat4 placement =
            Core::CalculateModelMatrix(Renderer::CalculateEntityDrawnTransform(m_registry, entity, 1.0f)) *
            model.skeletonTransform;
        return &m_skins.emplace_back(Skin{.entity = entity,
                                          .positions = Renderer::PoseBody(model.body, skinning, placement),
                                          .indices = model.body.indices});
    }

    Core::BoundingBox CalculateReachBox(const glm::vec3& center, const glm::dvec3& halfExtents, double margin)
    {
        const glm::dvec3 middle(center);
        return {.minimum = middle - halfExtents - margin, .maximum = middle + halfExtents + margin};
    }
}
