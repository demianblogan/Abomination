#include "Renderer/ReflectionProbes.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The compute shader works on squares of 8 x 8 pixels of a face, all six faces at once (see
        // ReflectionFilter.comp).
        constexpr int WorkGroupSize = 8;

        // The nearest and farthest a probe sees (meters): the town is about 600 m across.
        constexpr float CaptureNearPlane = 0.1f;
        constexpr float CaptureFarPlane = 1500.0f;

        // A probe as Lit.frag reads it (std430: three vec4): where it is and the layer of its cube map in the array, the
        // corners of its box, and in the w of boxMinimum 1 if it has a box, 0 if not.
        struct GPUReflectionProbe
        {
            glm::vec4 positionAndLayer{0.0f};
            glm::vec4 boxMinimum{0.0f};
            glm::vec4 boxMaximum{0.0f};
        };
        static_assert(sizeof(GPUReflectionProbe) == 48);

        // The volume of the box of a probe; a probe without a box holds everything, so it is the largest.
        float CalculateBoxVolume(const ReflectionProbePlacement& placement)
        {
            if (!placement.boxMinimum.has_value() || !placement.boxMaximum.has_value())
                return std::numeric_limits<float>::infinity();
            const glm::vec3 size = glm::max(*placement.boxMaximum - *placement.boxMinimum, glm::vec3(0.0f));
            return size.x * size.y * size.z;
        }

        int CalculateLevelSize(int level)
        {
            return std::max(ReflectionProbes::FaceSize >> level, 1);
        }
    }

    std::vector<ReflectionProbePlacement> SortReflectionProbes(std::vector<ReflectionProbePlacement> placements)
    {
        // Stable: probes of the same size keep the order of the map.
        std::ranges::stable_sort(placements, {}, CalculateBoxVolume);
        if (placements.size() > static_cast<std::size_t>(ReflectionProbes::MaximumProbeCount))
            placements.resize(ReflectionProbes::MaximumProbeCount);
        return placements;
    }

    glm::mat4 CalculateCubeFaceViewMatrix(const glm::vec3& position, int face)
    {
        // The direction every face looks along and its "up": OpenGL lays the faces of a cube map out as if seen from
        // inside the cube with the picture upside down (the t coordinate of a side face runs down -Y), so the sides look
        // with -Y up, the top towards +Z, the bottom towards -Z.
        static constexpr std::array<glm::vec3, 6> Forward = {
            glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f),
            glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, 0.0f, -1.0f),
        };
        static constexpr std::array<glm::vec3, 6> Up = {
            glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f),
        };
        const int index = std::clamp(face, 0, 5);
        return glm::lookAt(position, position + Forward[index], Up[index]);
    }

    std::expected<ReflectionProbes, std::string> ReflectionProbes::Create(
        const std::filesystem::path& filterShaderPath, std::vector<ReflectionProbePlacement> placements)
    {
        std::expected<GLShaderProgram, std::string> filterProgram = GLShaderProgram::CreateComputeFromFile(filterShaderPath);
        if (!filterProgram.has_value())
            return std::unexpected(filterProgram.error());
        return ReflectionProbes(std::move(*filterProgram), SortReflectionProbes(std::move(placements)));
    }

    ReflectionProbes::ReflectionProbes(GLShaderProgram filterProgram, std::vector<ReflectionProbePlacement> placements)
        : m_filterProgram(std::move(filterProgram))
        , m_placements(std::move(placements))
    {
        if (m_placements.empty())
            return;

        // The edges of the faces of a cube map blended with the faces next to them: without it a blurred reflection shows
        // the seams of the cube.
        glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

        // RGBA16F: the light of the world is HDR (the sun on a wall is far above 1).
        glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, &m_captureTexture);
        glTextureStorage2D(m_captureTexture, LevelCount, GL_RGBA16F, FaceSize, FaceSize);
        glTextureParameteri(m_captureTexture, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTextureParameteri(m_captureTexture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(m_captureTexture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(m_captureTexture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        glCreateRenderbuffers(1, &m_captureDepth);
        glNamedRenderbufferStorage(m_captureDepth, GL_DEPTH_COMPONENT32F, FaceSize, FaceSize);
        glCreateFramebuffers(1, &m_captureFramebuffer);
        glNamedFramebufferRenderbuffer(m_captureFramebuffer, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_captureDepth);

        // An array of cube maps: six layers (the faces) for every probe.
        const int count = static_cast<int>(m_placements.size());
        glCreateTextures(GL_TEXTURE_CUBE_MAP_ARRAY, 1, &m_probeTextures);
        glTextureStorage3D(m_probeTextures, LevelCount, GL_RGBA16F, FaceSize, FaceSize, 6 * count);
        glTextureParameteri(m_probeTextures, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTextureParameteri(m_probeTextures, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(m_probeTextures, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(m_probeTextures, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        std::vector<GPUReflectionProbe> probes;
        probes.reserve(m_placements.size());
        for (const ReflectionProbePlacement& placement : m_placements)
        {
            GPUReflectionProbe probe{.positionAndLayer = glm::vec4(placement.position, static_cast<float>(probes.size()))};
            if (placement.boxMinimum.has_value() && placement.boxMaximum.has_value())
            {
                probe.boxMinimum = glm::vec4(*placement.boxMinimum, 1.0f);
                probe.boxMaximum = glm::vec4(*placement.boxMaximum, 0.0f);
            }
            probes.push_back(probe);
        }
        m_probeBuffer.emplace(std::as_bytes(std::span(probes)));
    }

    ReflectionProbes::ReflectionProbes(ReflectionProbes&& other) noexcept
        : m_filterProgram(std::move(other.m_filterProgram))
        , m_placements(std::move(other.m_placements))
        , m_probeBuffer(std::move(other.m_probeBuffer))
        , m_captureTexture(std::exchange(other.m_captureTexture, 0))
        , m_captureDepth(std::exchange(other.m_captureDepth, 0))
        , m_captureFramebuffer(std::exchange(other.m_captureFramebuffer, 0))
        , m_probeTextures(std::exchange(other.m_probeTextures, 0))
        , m_isCaptured(std::exchange(other.m_isCaptured, false))
    {}

    ReflectionProbes& ReflectionProbes::operator=(ReflectionProbes&& other) noexcept
    {
        if (this != &other)
        {
            Release();
            m_filterProgram = std::move(other.m_filterProgram);
            m_placements = std::move(other.m_placements);
            m_probeBuffer = std::move(other.m_probeBuffer);
            m_captureTexture = std::exchange(other.m_captureTexture, 0);
            m_captureDepth = std::exchange(other.m_captureDepth, 0);
            m_captureFramebuffer = std::exchange(other.m_captureFramebuffer, 0);
            m_probeTextures = std::exchange(other.m_probeTextures, 0);
            m_isCaptured = std::exchange(other.m_isCaptured, false);
        }
        return *this;
    }

    ReflectionProbes::~ReflectionProbes()
    {
        Release();
    }

    void ReflectionProbes::Release() noexcept
    {
        // Deleting the name 0 is ignored by OpenGL, so a moved-from object deletes nothing.
        glDeleteFramebuffers(1, &m_captureFramebuffer);
        glDeleteRenderbuffers(1, &m_captureDepth);
        glDeleteTextures(1, &m_captureTexture);
        glDeleteTextures(1, &m_probeTextures);
        m_captureFramebuffer = m_captureDepth = m_captureTexture = m_probeTextures = 0;
    }

    void ReflectionProbes::Capture(const DrawWorld& drawWorld, const glm::vec3& clearColor)
    {
        PROFILE_ZONE();
        if (m_placements.empty())
            return;
        PROFILE_GPU_ZONE("Reflection probes");

        // 90 degrees and square: the six faces together see every direction once.
        const glm::mat4 projection = glm::perspective(glm::radians(90.0f), 1.0f, CaptureNearPlane, CaptureFarPlane);
        for (std::size_t index = 0; index < m_placements.size(); ++index)
        {
            const int layer = static_cast<int>(index);
            const glm::vec3& position = m_placements[index].position;

            // The six faces of the cube around the probe, into level 0 of the capture cube map.
            glBindFramebuffer(GL_FRAMEBUFFER, m_captureFramebuffer);
            glViewport(0, 0, FaceSize, FaceSize);
            for (int face = 0; face < 6; ++face)
            {
                glNamedFramebufferTextureLayer(m_captureFramebuffer, GL_COLOR_ATTACHMENT0, m_captureTexture, 0, face);
                glDepthMask(GL_TRUE);
                glClearColor(clearColor.r, clearColor.g, clearColor.b, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                drawWorld(View{
                    .viewMatrix = CalculateCubeFaceViewMatrix(position, face),
                    .projectionMatrix = projection,
                    .position = position,
                });
                // drawWorld may bind other framebuffers (none today); the next face goes into this one again.
                glBindFramebuffer(GL_FRAMEBUFFER, m_captureFramebuffer);
                glViewport(0, 0, FaceSize, FaceSize);
            }

            // Smaller copies of the faces (each pixel the average of four), which the filter reads instead of many
            // pixels of level 0 (see ReflectionFilter.comp), and level 0 itself, the mirror, copied as it is.
            glGenerateTextureMipmap(m_captureTexture);
            glCopyImageSubData(m_captureTexture, GL_TEXTURE_CUBE_MAP, 0, 0, 0, 0, m_probeTextures, GL_TEXTURE_CUBE_MAP_ARRAY,
                               0, 0, 0, 6 * layer, FaceSize, FaceSize, 6);

            // Every further level blurred as a surface of its roughness blurs what it reflects.
            m_filterProgram.Use();
            glBindTextureUnit(ReflectionFilterSourceTextureUnit, m_captureTexture);
            m_filterProgram.SetUniform(ReflectionFilterLayerUniform, layer);
            for (int level = 1; level < LevelCount; ++level)
            {
                const int size = CalculateLevelSize(level);
                m_filterProgram.SetUniform(ReflectionFilterRoughnessUniform,
                                           static_cast<float>(level) / static_cast<float>(LevelCount - 1));
                m_filterProgram.SetUniform(ReflectionFilterSizeUniform, size);
                glBindImageTexture(ReflectionFilterTargetImageUnit, m_probeTextures, level, GL_TRUE, 0, GL_WRITE_ONLY,
                                   GL_RGBA16F);
                glDispatchCompute((size + WorkGroupSize - 1) / WorkGroupSize, (size + WorkGroupSize - 1) / WorkGroupSize, 6);
            }
        }

        // The written levels seen by the texture reads of Lit.frag.
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        m_isCaptured = true;
    }

    void ReflectionProbes::Bind(std::uint32_t unit, std::uint32_t storageBinding) const
    {
        glBindTextureUnit(unit, m_probeTextures);
        if (m_probeBuffer.has_value())
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, storageBinding, m_probeBuffer->GetID());
    }

    std::size_t ReflectionProbes::GetVideoMemorySize() const noexcept
    {
        // 8 bytes a pixel (four 16-bit numbers), six faces of every probe, every level.
        std::size_t size = 0;
        for (int level = 0; level < LevelCount; ++level)
            size += static_cast<std::size_t>(CalculateLevelSize(level)) * CalculateLevelSize(level);
        return size * 8 * 6 * m_placements.size();
    }
}
