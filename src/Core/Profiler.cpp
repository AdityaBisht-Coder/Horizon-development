#include "horizon/Core/Profiler.hpp"

#include <algorithm>
#include <cmath>

namespace horizon
{
    Profiler::Profiler(
        double rollingWindowSeconds,
        std::size_t maxHistorySamples
    )
        : rollingWindowSeconds(
            std::isfinite(rollingWindowSeconds) &&
            rollingWindowSeconds > 0.0
                ? rollingWindowSeconds
                : 1.0
        ),
          maxHistorySamples(maxHistorySamples > 0 ? maxHistorySamples : 60)
    {
        frameTimeHistoryMs.reserve(this->maxHistorySamples);
    }

    void Profiler::recordFrame(double frameTimeSeconds)
    {
        // Reject invalid frame durations.
        if (!std::isfinite(frameTimeSeconds) ||
            frameTimeSeconds <= 0.0)
        {
            return;
        }

        const double ms = frameTimeSeconds * 1000.0;
        lastFrameTimeMilliseconds = ms;

        if (frameTimes.empty())
        {
            minFrameTimeMilliseconds = ms;
            maxFrameTimeMilliseconds = ms;
        }
        else
        {
            minFrameTimeMilliseconds = std::min(minFrameTimeMilliseconds, ms);
            maxFrameTimeMilliseconds = std::max(maxFrameTimeMilliseconds, ms);
        }

        frameTimes.push_back(frameTimeSeconds);
        accumulatedFrameTimeSeconds += frameTimeSeconds;

        // Keep only the most recent rolling time window.
        while (frameTimes.size() > 1 &&
               accumulatedFrameTimeSeconds > rollingWindowSeconds)
        {
            accumulatedFrameTimeSeconds -= frameTimes.front();
            frameTimes.pop_front();
        }

        if (accumulatedFrameTimeSeconds > 0.0)
        {
            framesPerSecond =
                static_cast<double>(frameTimes.size()) /
                accumulatedFrameTimeSeconds;
        }

        // Maintain fixed-size frame-time history for visualization.
        if (frameTimeHistoryMs.size() >= maxHistorySamples)
        {
            frameTimeHistoryMs.erase(frameTimeHistoryMs.begin());
        }
        frameTimeHistoryMs.push_back(static_cast<float>(ms));
    }

    void Profiler::reset()
    {
        frameTimes.clear();
        frameTimeHistoryMs.clear();

        accumulatedFrameTimeSeconds = 0.0;
        framesPerSecond = 0.0;
        lastFrameTimeMilliseconds = 0.0;
        minFrameTimeMilliseconds = 0.0;
        maxFrameTimeMilliseconds = 0.0;

        renderStats = RenderStats{};
        physicsTimeMs = 0.0;
        renderTimeMs = 0.0;
        uiTimeMs = 0.0;
    }

    double Profiler::getFPS() const noexcept
    {
        return framesPerSecond;
    }

    double Profiler::getFrameTimeMs() const noexcept
    {
        return lastFrameTimeMilliseconds;
    }

    double Profiler::getAverageFrameTimeMs() const noexcept
    {
        if (frameTimes.empty())
        {
            return 0.0;
        }
        return (accumulatedFrameTimeSeconds * 1000.0) /
               static_cast<double>(frameTimes.size());
    }

    double Profiler::getMinFrameTimeMs() const noexcept
    {
        return minFrameTimeMilliseconds;
    }

    double Profiler::getMaxFrameTimeMs() const noexcept
    {
        return maxFrameTimeMilliseconds;
    }

    std::size_t Profiler::getSampleCount() const noexcept
    {
        return frameTimes.size();
    }

    const std::vector<float>& Profiler::getFrameTimeHistory() const noexcept
    {
        return frameTimeHistoryMs;
    }

    void Profiler::setRenderStats(const RenderStats& stats) noexcept
    {
        renderStats = stats;
    }

    const RenderStats& Profiler::getRenderStats() const noexcept
    {
        return renderStats;
    }

    void Profiler::setPhysicsTimeMs(double ms) noexcept
    {
        physicsTimeMs = (std::isfinite(ms) && ms >= 0.0) ? ms : 0.0;
    }

    double Profiler::getPhysicsTimeMs() const noexcept
    {
        return physicsTimeMs;
    }

    void Profiler::setRenderTimeMs(double ms) noexcept
    {
        renderTimeMs = (std::isfinite(ms) && ms >= 0.0) ? ms : 0.0;
    }

    double Profiler::getRenderTimeMs() const noexcept
    {
        return renderTimeMs;
    }

    void Profiler::setUiTimeMs(double ms) noexcept
    {
        uiTimeMs = (std::isfinite(ms) && ms >= 0.0) ? ms : 0.0;
    }

    double Profiler::getUiTimeMs() const noexcept
    {
        return uiTimeMs;
    }
}
