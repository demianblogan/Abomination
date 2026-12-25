#pragma once

#include "Core/Math/BoundingBox.h"
#include "Renderer/Animation/PosedBody.h"

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <list>
#include <span>
#include <vector>

namespace Abomination::Renderer
{
    class ModelStore;
}

namespace Abomination::Gameplay
{
    // The skins of the creatures as they stand in this tick: what the weapons hit. The box of a creature
    // (Physics::CharacterBody) is only for walking: it does not turn, so it is as wide as a dog is long whichever way the
    // dog faces, and a shot through the air beside it would hurt. A skin is posed at the first question about it, then kept:
    // make one of these for a tick, not longer.
    class PosedBodies
    {
    public:
        PosedBodies(const entt::registry& registry, const Renderer::ModelStore& models);

        struct Skin
        {
            entt::entity entity = entt::null;
            std::vector<glm::vec3> positions;
            std::span<const std::uint32_t> indices;
        };

        // The skin of entity in the world; nullptr if it has none (a target of a test): its box is hit then.
        [[nodiscard]] const Skin* FindSkin(entt::entity entity);

    private:
        const entt::registry& m_registry;
        const Renderer::ModelStore& m_models;
        // A list: a skin stays where it is when another is added.
        std::list<Skin> m_skins;
    };

    // The box of a character at center, grown by margin on every side: a head or a paw reaches out of it, in a leap most of
    // all. What does not touch this box is not worth posing the skin.
    [[nodiscard]] Core::BoundingBox CalculateReachBox(const glm::vec3& center, const glm::dvec3& halfExtents, double margin);

    // How far a skin may reach out of the box of its character (meters).
    inline constexpr double SkinOverBox = 0.4;
}
