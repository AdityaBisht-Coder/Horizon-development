#include "horizon/Renderer/GpuTimer.hpp"

#include <glad/gl.h>

namespace horizon
{
    GpuTimerRing::~GpuTimerRing()
    {
        destroy();
    }

    bool GpuTimerRing::create()
    {
        destroy();

        // Verify OpenGL 3.3+ query entry points are actually loaded.
        if (glGenQueries == nullptr || glDeleteQueries == nullptr ||
            glBeginQuery == nullptr || glEndQuery == nullptr ||
            glGetQueryObjectiv == nullptr || glGetQueryObjectui64v == nullptr)
        {
            supported = false;
            initialized = false;
            return false;
        }

        // Verify GL_TIME_ELAPSED counter bit depth > 0 (driver genuinely supports GPU timer queries).
        GLint queryBits = 0;
        glGetQueryiv(GL_TIME_ELAPSED, GL_QUERY_COUNTER_BITS, &queryBits);
        if (queryBits <= 0)
        {
            supported = false;
            initialized = false;
            return false;
        }

        for (auto& ring : rings)
        {
            glGenQueries(static_cast<GLsizei>(kRingSize), ring.queries.data());
            ring.pending.fill(false);
            ring.writeIdx = 0;
            ring.active = false;
            ring.hasSample = false;
            ring.lastMs = 0.0;
        }

        supported = true;
        initialized = true;
        anyActive = false;
        return true;
    }

    void GpuTimerRing::destroy()
    {
        if (initialized && glDeleteQueries != nullptr)
        {
            for (auto& ring : rings)
            {
                if (ring.active && glEndQuery != nullptr)
                {
                    glEndQuery(GL_TIME_ELAPSED);
                    ring.active = false;
                }
                glDeleteQueries(static_cast<GLsizei>(kRingSize), ring.queries.data());
                ring.queries.fill(0);
                ring.pending.fill(false);
                ring.writeIdx = 0;
                ring.hasSample = false;
                ring.lastMs = 0.0;
            }
        }
        initialized = false;
        supported = false;
        anyActive = false;
    }

    void GpuTimerRing::resetPending()
    {
        for (auto& ring : rings)
        {
            if (ring.active && initialized && glEndQuery != nullptr)
            {
                glEndQuery(GL_TIME_ELAPSED);
            }
            ring.pending.fill(false);
            ring.writeIdx = 0;
            ring.active = false;
            ring.hasSample = false;
            ring.lastMs = 0.0;
        }
        anyActive = false;
    }

    void GpuTimerRing::pollResults()
    {
        if (!initialized || !supported) return;

        for (auto& ring : rings)
        {
            // Poll oldest pending slot(s) first; stop as soon as a slot is not ready (non-blocking!).
            for (std::size_t i = 0; i < kRingSize; ++i)
            {
                const std::size_t idx = (ring.writeIdx + i) % kRingSize;
                if (!ring.pending[idx] || ring.queries[idx] == 0) continue;

                GLint available = GL_FALSE;
                glGetQueryObjectiv(ring.queries[idx], GL_QUERY_RESULT_AVAILABLE, &available);
                if (available == GL_TRUE)
                {
                    GLuint64 elapsedNs = 0;
                    glGetQueryObjectui64v(ring.queries[idx], GL_QUERY_RESULT, &elapsedNs);
                    ring.lastMs = static_cast<double>(elapsedNs) / 1000000.0;
                    ring.hasSample = true;
                    ring.pending[idx] = false;
                }
            }
        }
    }

    void GpuTimerRing::beginPass(GpuPass pass)
    {
        if (!initialized || !supported || anyActive) return;
        auto& ring = rings[static_cast<std::size_t>(pass)];
        const std::size_t idx = ring.writeIdx;
        if (ring.pending[idx] || ring.queries[idx] == 0)
        {
            // GPU hasn't finished this ring slot yet — skip rather than stall!
            return;
        }
        glBeginQuery(GL_TIME_ELAPSED, ring.queries[idx]);
        ring.active = true;
        anyActive = true;
    }

    void GpuTimerRing::endPass(GpuPass pass)
    {
        if (!initialized || !supported) return;
        auto& ring = rings[static_cast<std::size_t>(pass)];
        if (!ring.active) return;

        glEndQuery(GL_TIME_ELAPSED);
        ring.pending[ring.writeIdx] = true;
        ring.writeIdx = (ring.writeIdx + 1) % kRingSize;
        ring.active = false;
        anyActive = false;
    }

    double GpuTimerRing::getPassMs(GpuPass pass) const noexcept
    {
        return rings[static_cast<std::size_t>(pass)].lastMs;
    }

    double GpuTimerRing::getTotalMs() const noexcept
    {
        double total = 0.0;
        for (const auto& ring : rings)
        {
            if (ring.hasSample) total += ring.lastMs;
        }
        return total;
    }

    bool GpuTimerRing::hasValidSample(GpuPass pass) const noexcept
    {
        return rings[static_cast<std::size_t>(pass)].hasSample;
    }

    bool GpuTimerRing::hasAnyValidSample() const noexcept
    {
        for (const auto& ring : rings)
        {
            if (ring.hasSample) return true;
        }
        return false;
    }
}
