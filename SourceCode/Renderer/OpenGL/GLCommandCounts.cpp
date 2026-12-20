#include "Renderer/OpenGL/GLCommandCounts.h"

namespace Abomination::Renderer
{
    namespace
    {
        // Plain numbers, not atomics: only the main thread draws.
        GLCommandCounts g_counts;
    }

    void CountDraw() noexcept
    {
        ++g_counts.draws;
    }

    void CountProgramChange() noexcept
    {
        ++g_counts.programs;
    }

    void CountMaterialChange() noexcept
    {
        ++g_counts.materials;
    }

    GLCommandCounts GetGLCommandCounts() noexcept
    {
        return g_counts;
    }
}
