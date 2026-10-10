#include "Renderer/Fog.h"

#include <cmath>

namespace Abomination::Renderer
{
    float CalculateFogTransmittance(const Fog& fog, float distance, float cameraHeight, float pointHeight)
    {
        if (fog.density <= 0.0f)
            return 1.0f;

        const float atEyes = fog.density * std::exp(-fog.heightFalloff * (cameraHeight - fog.baseHeight));
        const float rise = fog.heightFalloff * (pointHeight - cameraHeight);
        const float average = std::abs(rise) > 1e-4f ? (1.0f - std::exp(-rise)) / rise : 1.0f;

        return std::exp(-atEyes * distance * average);
    }
}
