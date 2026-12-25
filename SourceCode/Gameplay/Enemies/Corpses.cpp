#include "Gameplay/Enemies/Corpses.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Gameplay/Animation/Animator.h"
#include "Gameplay/Characters/Health.h"
#include "Gameplay/Effects/Gibs.h"
#include "Gameplay/Enemies/LimpBody.h"
#include "Gameplay/GameplayState.h"
#include "Physics/CharacterBody.h"
#include "Physics/Ragdoll.h"
#include "Renderer/DrawOffset.h"
#include "Renderer/ModelPose.h"
#include "Renderer/ModelRenderer.h"
#include "Renderer/RenderSystem.h"
#include "World/CollisionBrush.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace Abomination::Gameplay
{
    namespace
    {
        // The transform and the box of the entity go around its body: where it is lit, culled and first tested by shots.
        void WrapBody(entt::registry& registry, entt::entity entity, const LimpBody& body)
        {
            glm::vec3 low(std::numeric_limits<float>::max());
            glm::vec3 high(std::numeric_limits<float>::lowest());
            for (const Physics::RagdollPoint& point : body.ragdoll.points)
            {
                low = glm::min(low, point.position - point.radius);
                high = glm::max(high, point.position + point.radius);
            }
            registry.get<Core::Transform>(entity).position = (low + high) * 0.5f;
            Physics::CharacterBody& box = registry.get<Physics::CharacterBody>(entity);
            box.halfExtents = glm::dvec3(high - low) * 0.5;
            box.velocity = glm::vec3(0.0f);
        }
    }

    void AddBlow(entt::registry& registry, entt::entity entity, const CorpseSettings& settings, const glm::vec3& place,
                 const glm::vec3& direction, float push)
    {
        registry.get_or_emplace<Blows>(entity).blows.push_back(
            {.place = place, .direction = direction, .velocity = (direction + glm::vec3(0.0f, settings.lift, 0.0f)) * push});
    }

    void LayDownCorpse(GameplayState& state, entt::registry& registry, entt::entity entity, const LimpShape& shape,
                       const Renderer::ModelStore& models, World::BrushSet brushes)
    {
        // What the killing blow had left over does not count: the body bursts by the blows it takes lying there.
        if (Health* health = registry.try_get<Health>(entity); health != nullptr)
            health->overkill = 0.0f;

        registry.emplace<Corpse>(entity, Corpse{.order = state.nextCorpseOrder++});
        registry.remove<Animator>(entity);

        // A model without this skeleton (a missing file) stays as it is where it died.
        const Renderer::Model& model = models.Get(registry.get<Renderer::ModelRenderer>(entity).model);
        const Renderer::ModelPose* pose = registry.try_get<Renderer::ModelPose>(entity);
        if (!model.skeleton.has_value())
            return;
        const glm::mat4 modelToWorld =
            Core::CalculateModelMatrix(Renderer::CalculateEntityDrawnTransform(registry, entity, 1.0f)) *
            model.skeletonTransform;
        std::optional<LimpBody> body =
            CreateLimpBody(shape, *model.skeleton, pose != nullptr ? pose->jointMatrices : model.restJointMatrices,
                           modelToWorld, registry.get<Physics::CharacterBody>(entity).velocity);
        if (!body.has_value())
            return;

        // The pose of the clip may break the rules a little: put right before it moves, so the correction throws nothing. Then
        // the paws that reached into a wall or a floor come out of it.
        Physics::RelaxRagdoll(body->ragdoll);
        Physics::FreeRagdoll(body->ragdoll, brushes, registry.get<Core::Transform>(entity).position);

        // From now on the pose holds everything the drawing was moved by.
        registry.remove<Renderer::DrawOffset>(entity);
        registry.emplace<LimpBody>(entity, std::move(*body));
    }

    bool BurstIfTornApart(GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio, entt::entity entity,
                          const glm::vec3& shotFrom)
    {
        const Health* health = registry.try_get<Health>(entity);
        if (health == nullptr || !DoesBodyBurst(*health, registry.all_of<Corpse>(entity), state.gibs.settings))
            return false;

        GibBurst burst{.body = registry.get<Core::Transform>(entity)};
        if (const LimpBody* limp = registry.try_get<LimpBody>(entity); limp != nullptr)
            burst.pieces = FindLimpPieces(*limp);

        // The wound is the middle of all that hit it in this tick. The more pellets, the harder it bursts; the axe, one blow,
        // only breaks it apart.
        burst.wound = burst.body.position;
        glm::vec3 way = burst.body.position - shotFrom;
        if (const Blows* blows = registry.try_get<Blows>(entity); blows != nullptr && !blows->blows.empty())
        {
            glm::vec3 places(0.0f);
            way = glm::vec3(0.0f);
            for (const Blows::Blow& blow : blows->blows)
            {
                places += blow.place;
                way += blow.direction;
            }
            const auto count = static_cast<float>(blows->blows.size());
            burst.wound = places / count;
            burst.force = std::min(0.6f + 0.06f * count, 1.2f);
        }
        const float length = glm::length(way);
        burst.shot = length > 1e-4f ? way / length : glm::vec3(0.0f);

        registry.destroy(entity);
        BurstIntoGibs(state, registry, audio, burst);
        return true;
    }

    void UpdateCorpses(GameplayState& state, entt::registry& registry, World::BrushSet brushes,
                       Audio::AudioEngine& audio, const glm::vec3& shotFrom, float tickDuration)
    {
        PROFILE_ZONE();

        // Bodies shot to pieces burst (collected first: a burst destroys its entity).
        std::vector<entt::entity> corpseEntities;
        for (const auto [entity, corpse] : registry.view<const Corpse>().each())
            corpseEntities.push_back(entity);
        for (const entt::entity entity : corpseEntities)
            static_cast<void>(BurstIfTornApart(state, registry, audio, entity, shotFrom));

        // Too many bodies: the oldest ones that do not sink yet start to. A sinking body takes no more shots.
        std::vector<std::pair<std::uint64_t, entt::entity>> lying;
        for (const auto [entity, corpse] : registry.view<const Corpse>().each())
            if (!corpse.isSinking)
                lying.emplace_back(corpse.order, entity);
        const auto excess = static_cast<std::ptrdiff_t>(lying.size()) - std::max(state.maximumCorpses, 0);
        if (excess > 0)
        {
            std::ranges::sort(lying);
            for (std::ptrdiff_t index = 0; index < excess; ++index)
            {
                const entt::entity entity = lying[static_cast<std::size_t>(index)].second;
                registry.get<Corpse>(entity).isSinking = true;
                registry.remove<Health>(entity);
            }
        }

        std::vector<entt::entity> gone;
        for (const auto [entity, corpse, body] : registry.view<Corpse, LimpBody>().each())
        {
            if (const Blows* blows = registry.try_get<Blows>(entity); blows != nullptr)
                for (const Blows::Blow& blow : blows->blows)
                    Physics::PushRagdoll(body.ragdoll, blow.place, blow.velocity, state.corpseSettings.pushReach);

            if (corpse.isSinking)
            {
                // As it lies, straight down; gone once all of it is under the floor.
                const float step = CorpseSinkSpeed * tickDuration;
                corpse.sunkDepth += step;
                for (Physics::RagdollPoint& point : body.ragdoll.points)
                {
                    point.positionBefore = point.position;
                    point.position.y -= step;
                }
                if (corpse.sunkDepth > 2.0f * static_cast<float>(registry.get<Physics::CharacterBody>(entity).halfExtents.y))
                    gone.push_back(entity);
            }
            else
            {
                Physics::UpdateRagdoll(body.ragdoll, brushes, state.corpseSettings.ragdoll, state.physicsSettings.gravity,
                                       tickDuration);
            }
            WrapBody(registry, entity, body);
        }
        registry.destroy(gone.begin(), gone.end());
    }
}
