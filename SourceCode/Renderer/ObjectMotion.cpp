#include "Renderer/ObjectMotion.h"

namespace Abomination::Renderer
{
    void ObjectMotion::BeginFrame(float windTime)
    {
        ++m_frame;
        m_previousWindTime = m_hasWindTime ? m_windTime : windTime;
        m_windTime = windTime;
        m_hasWindTime = true;

        // What was not drawn in the last frame is forgotten: it will not be anyone's previous again.
        std::erase_if(m_entries, [this](const auto& pair) { return pair.second.frame + 1 < m_frame; });
    }

    ObjectMotion::Previous ObjectMotion::Track(entt::entity entity, const glm::mat4& placement,
                                               std::span<const glm::mat4> joints)
    {
        Entry& entry = m_entries[entity];
        if (entry.frame != m_frame)
        {
            // Drawn the frame before: that is the previous. Otherwise (new, or not drawn then) the previous is now. The
            // vectors swap, so a pose is copied once a frame and nothing is allocated once they are large enough.
            const bool wasDrawnBefore = entry.frame != 0 && entry.frame + 1 == m_frame && entry.joints.size() == joints.size();
            entry.previousPlacement = wasDrawnBefore ? entry.placement : placement;
            std::swap(entry.previousJoints, entry.joints);
            entry.joints.assign(joints.begin(), joints.end());
            if (!wasDrawnBefore)
                entry.previousJoints = entry.joints;
            entry.placement = placement;
            entry.frame = m_frame;
        }
        return {entry.previousPlacement, entry.previousJoints};
    }
}
