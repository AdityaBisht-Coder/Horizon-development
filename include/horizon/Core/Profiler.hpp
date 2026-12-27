#pragma once

#include <chrono>
#include <cstddef>
#include <deque>
#include <vector>

namespace horizon
{
    struct RenderStats
    {
        std::size_t objectCount = 0;
        std::size_t visibleObjectCount = 0;
        std::size_t drawCalls = 0;
        std::size_t vertexCount = 0;
        std::size_t triangleCount = 0;
        std::size_t meshCacheCount = 0;
        std::size_t activeLightCount = 0;
        std::size_t droppedPointLights = 0;
    };

    class Profiler
    {
    public:
        explicit Profiler(
            double rollingWindowSeconds = 1.0,
            std::size_t maxHistorySamples = 180
        );

        void recordFrame(double frameTimeSeconds);

        void reset();

        double getFPS() const noexcept;
        double getFrameTimeMs() const noexcept;
        double getAverageFrameTimeMs() const noexcept;
        double getMinFrameTimeMs() const noexcept;
        double getMaxFrameTimeMs() const noexcept;

        std::size_t getSampleCount() const noexcept;

        const std::vector<float>& getFrameTimeHistory() const noexcept;

        void setRenderStats(const RenderStats& stats) noexcept;
        const RenderStats& getRenderStats() const noexcept;

        void setPhysicsTimeMs(double ms) noexcept;
        double getPhysicsTimeMs() const noexcept;

        void setRenderTimeMs(double ms) noexcept;
        double getRenderTimeMs() const noexcept;

        void setUiTimeMs(double ms) noexcept;
        double getUiTimeMs() const noexcept;

    private:
        double rollingWindowSeconds;
        std::size_t maxHistorySamples;

        std::deque<double> frameTimes;
        std::vector<float> frameTimeHistoryMs;

        double accumulatedFrameTimeSeconds = 0.0;
        double framesPerSecond = 0.0;
        double lastFrameTimeMilliseconds = 0.0;
        double minFrameTimeMilliseconds = 0.0;
        double maxFrameTimeMilliseconds = 0.0;

        RenderStats renderStats{};
        double physicsTimeMs = 0.0;
        double renderTimeMs = 0.0;
        double uiTimeMs = 0.0;
    };

    class ScopedTimerMs
    {
    public:
        explicit ScopedTimerMs(double& targetMs) noexcept
            : target(targetMs),
              startTime(std::chrono::steady_clock::now())
        {
        }

        ~ScopedTimerMs()
        {
            const auto endTime = std::chrono::steady_clock::now();
            target = std::chrono::duration<double, std::milli>(
                endTime - startTime
            ).count();
        }

        ScopedTimerMs(const ScopedTimerMs&) = delete;
        ScopedTimerMs& operator=(const ScopedTimerMs&) = delete;

    private:
        double& target;
        std::chrono::steady_clock::time_point startTime;
    };
}
