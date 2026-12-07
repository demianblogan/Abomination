#include "Renderer/OpenGL/GPUFrameTimer.h"

#include <glad/gl.h>

#include <utility>

namespace Abomination::Renderer
{
    GPUFrameTimer::GPUFrameTimer()
    {
        glGenQueries(static_cast<GLsizei>(m_queries.size()), m_queries.data());
    }

    GPUFrameTimer::~GPUFrameTimer()
    {
        // Query names of 0 are ignored, so a moved-from timer deletes nothing.
        glDeleteQueries(static_cast<GLsizei>(m_queries.size()), m_queries.data());
    }

    GPUFrameTimer::GPUFrameTimer(GPUFrameTimer&& other) noexcept
        : m_queries(std::exchange(other.m_queries, {}))
        , m_nextWritten(other.m_nextWritten)
        , m_nextRead(other.m_nextRead)
    {}

    GPUFrameTimer& GPUFrameTimer::operator=(GPUFrameTimer&& other) noexcept
    {
        if (this != &other)
        {
            glDeleteQueries(static_cast<GLsizei>(m_queries.size()), m_queries.data());
            m_queries = std::exchange(other.m_queries, {});
            m_nextWritten = other.m_nextWritten;
            m_nextRead = other.m_nextRead;
        }
        return *this;
    }

    void GPUFrameTimer::Begin()
    {
        // A full ring: the oldest pair was never read, so it is dropped and written again.
        if (m_nextWritten - m_nextRead >= RingSize)
            ++m_nextRead;

        // GL_TIMESTAMP: the GPU writes its clock (nanoseconds) into the query when it gets to this point of the commands.
        glQueryCounter(m_queries[(m_nextWritten % RingSize) * 2], GL_TIMESTAMP);
    }

    void GPUFrameTimer::End()
    {
        glQueryCounter(m_queries[(m_nextWritten % RingSize) * 2 + 1], GL_TIMESTAMP);
        ++m_nextWritten;
    }

    std::optional<float> GPUFrameTimer::Collect()
    {
        if (m_nextRead == m_nextWritten)
            return std::nullopt;

        // The end is written after the start, so when the end is available both are.
        const GLuint start = m_queries[(m_nextRead % RingSize) * 2];
        const GLuint end = m_queries[(m_nextRead % RingSize) * 2 + 1];
        GLint isAvailable = GL_FALSE;
        glGetQueryObjectiv(end, GL_QUERY_RESULT_AVAILABLE, &isAvailable);
        if (isAvailable == GL_FALSE)
            return std::nullopt;

        GLuint64 startNanoseconds = 0;
        GLuint64 endNanoseconds = 0;
        glGetQueryObjectui64v(start, GL_QUERY_RESULT, &startNanoseconds);
        glGetQueryObjectui64v(end, GL_QUERY_RESULT, &endNanoseconds);
        ++m_nextRead;

        return static_cast<float>(static_cast<double>(endNanoseconds - startNanoseconds) / 1e6);
    }
}
