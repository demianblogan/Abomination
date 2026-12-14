#include "Renderer/ReflectionProbes.h"

#include <glm/vec4.hpp>
#include <gtest/gtest.h>

namespace Abomination::Renderer
{
    namespace
    {
        ReflectionProbePlacement MakeProbe(float x, float boxSize)
        {
            ReflectionProbePlacement probe{.position = glm::vec3(x, 0.0f, 0.0f)};
            if (boxSize > 0.0f)
            {
                probe.boxMinimum = glm::vec3(x - boxSize, -boxSize, -boxSize);
                probe.boxMaximum = glm::vec3(x + boxSize, boxSize, boxSize);
            }
            return probe;
        }

        constexpr float Tolerance = 1e-5f;
    }

    TEST(ReflectionProbes, SmallestBoxesComeFirstAndTheOpenAirLast)
    {
        // A street (box of 20 m), the open air (no box), a room (4 m) inside the street: a surface in the room takes the
        // room, one in the street the street, one elsewhere the open air.
        const std::vector<ReflectionProbePlacement> sorted =
            SortReflectionProbes({MakeProbe(1.0f, 10.0f), MakeProbe(2.0f, 0.0f), MakeProbe(3.0f, 2.0f)});

        ASSERT_EQ(sorted.size(), 3u);
        EXPECT_EQ(sorted[0].position.x, 3.0f);
        EXPECT_EQ(sorted[1].position.x, 1.0f);
        EXPECT_EQ(sorted[2].position.x, 2.0f);
        EXPECT_FALSE(sorted[2].boxMinimum.has_value());
    }

    TEST(ReflectionProbes, NoMoreProbesThanTheBufferHolds)
    {
        const std::vector<ReflectionProbePlacement> many(ReflectionProbes::MaximumProbeCount + 5, MakeProbe(0.0f, 1.0f));
        EXPECT_EQ(SortReflectionProbes(many).size(), static_cast<std::size_t>(ReflectionProbes::MaximumProbeCount));
    }

    TEST(ReflectionProbes, EveryFaceOfTheCubeLooksAlongItsAxis)
    {
        // The point 1 m along the axis of a face lies straight ahead of the eye (on -Z of the view, the forward of
        // OpenGL), wherever the probe stands.
        const glm::vec3 position(5.0f, 2.0f, -3.0f);
        const glm::vec3 axes[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        for (int face = 0; face < 6; ++face)
        {
            const glm::vec4 ahead = CalculateCubeFaceViewMatrix(position, face) * glm::vec4(position + axes[face], 1.0f);
            EXPECT_NEAR(ahead.x, 0.0f, Tolerance) << "face " << face;
            EXPECT_NEAR(ahead.y, 0.0f, Tolerance) << "face " << face;
            EXPECT_NEAR(ahead.z, -1.0f, Tolerance) << "face " << face;
        }
    }

    TEST(ReflectionProbes, SideFacesAreUpsideDownAsOpenGLLaysThemOut)
    {
        // A side face of a cube map has its t coordinate running down the world: up in the world is down in the picture.
        const glm::vec4 above = CalculateCubeFaceViewMatrix(glm::vec3(0.0f), 0) * glm::vec4(1.0f, 1.0f, 0.0f, 1.0f);
        EXPECT_LT(above.y, 0.0f);
    }
}
