#pragma once

#include <cstddef>

namespace Abomination::Gameplay
{
    // What hurt a character: it decides the sound of the blow (a strike, a bite, later a bullet, an explosion).
    enum class DamageKind
    {
        Melee,
        Bite,
        Count,
    };

    inline constexpr std::size_t DamageKindCount = static_cast<std::size_t>(DamageKind::Count);
}
