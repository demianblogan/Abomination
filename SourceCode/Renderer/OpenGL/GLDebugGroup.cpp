#include "Renderer/OpenGL/GLDebugGroup.h"

#include "Core/Profiling/ProfileZone.h"

#include <glad/gl.h>

#include <cstring>
#include <string>
#include <unordered_map>

namespace Abomination::Renderer
{
    namespace
    {
        // The names of the plots of a group. Tracy keeps the pointer of a plot name and reads it later, so the names are
        // made once per group and kept until the game ends (a map keeps its strings in place as it grows).
        struct PlotNames
        {
            std::string draws;
            std::string programs;
            std::string materials;
        };

        [[maybe_unused]] const PlotNames& GetPlotNames(const char* group)
        {
            static std::unordered_map<const char*, PlotNames> names;
            const auto [found, isNew] = names.try_emplace(group);
            if (isNew)
                found->second = {.draws = std::string("Draws: ") + group,
                                 .programs = std::string("Programs: ") + group,
                                 .materials = std::string("Materials: ") + group};
            return found->second;
        }
    }

    GLDebugGroup::GLDebugGroup(const char* name)
        : m_name(name)
        , m_countsAtStart(GetGLCommandCounts())
    {
        // GL_DEBUG_SOURCE_APPLICATION: the group comes from our code, not from the driver. The id (0) is ours to choose and
        // is not used. The length is passed, so the name needs no terminating zero.
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, static_cast<GLsizei>(std::strlen(name)), name);
    }

    GLDebugGroup::~GLDebugGroup()
    {
        glPopDebugGroup();
#ifdef TRACY_ENABLE
        if (TracyIsStarted)
        {
            const GLCommandCounts counts = GetGLCommandCounts();
            const PlotNames& names = GetPlotNames(m_name);
            TracyPlot(names.draws.c_str(), static_cast<std::int64_t>(counts.draws - m_countsAtStart.draws));
            TracyPlot(names.programs.c_str(), static_cast<std::int64_t>(counts.programs - m_countsAtStart.programs));
            TracyPlot(names.materials.c_str(), static_cast<std::int64_t>(counts.materials - m_countsAtStart.materials));
        }
#endif
    }
}
