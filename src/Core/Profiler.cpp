#include "horizon/Core/Profiler.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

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
          maxHistorySamples(std::clamp<std::size_t>(maxHistorySamples > 0 ? maxHistorySamples : 180, 16, kMaxHistoryCapacity))
    {
        frameTimeHistoryMs.reserve(kMaxHistoryCapacity);
        fpsHistory.reserve(kMaxHistoryCapacity);
        gpuTimeHistoryMs.reserve(kMaxHistoryCapacity);
        memoryHistoryMb.reserve(kMaxHistoryCapacity);
    }

    void Profiler::pushBounded(std::vector<float>& buf, float value)
    {
        if (buf.size() >= maxHistorySamples)
        {
            const std::size_t drop = (buf.size() - maxHistorySamples) + 1;
            if (drop < buf.size())
            {
                std::memmove(buf.data(), buf.data() + drop, (buf.size() - drop) * sizeof(float));
                buf.resize(buf.size() - drop);
            }
            else
            {
                buf.clear();
            }
        }
        buf.push_back(value);
    }

    void Profiler::setHistoryLength(std::size_t len)
    {
        maxHistorySamples = std::clamp<std::size_t>(len, 16, kMaxHistoryCapacity);
        auto trim = [this](std::vector<float>& buf) {
            if (buf.size() > maxHistorySamples)
            {
                const std::size_t drop = buf.size() - maxHistorySamples;
                std::memmove(buf.data(), buf.data() + drop, maxHistorySamples * sizeof(float));
                buf.resize(maxHistorySamples);
            }
        };
        trim(frameTimeHistoryMs);
        trim(fpsHistory);
        trim(gpuTimeHistoryMs);
        trim(memoryHistoryMb);
    }

    std::size_t Profiler::getHistoryLength() const noexcept
    {
        return maxHistorySamples;
    }

    std::uint64_t Profiler::queryProcessWorkingSetBytes() noexcept
    {
#ifdef _WIN32
        PROCESS_MEMORY_COUNTERS pmc{};
        if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
        {
            return static_cast<std::uint64_t>(pmc.WorkingSetSize);
        }
#endif
        return 0;
    }

    void Profiler::recordFrame(double frameTimeSeconds)
    {
        // Reject invalid or sub-microsecond noise frame durations so Min never reads 0.00 ms.
        if (!std::isfinite(frameTimeSeconds) ||
            frameTimeSeconds < 1e-6)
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

        // Sample OS working set every 10 frames to keep overhead negligible (~100 ns amortized).
        if (memQueryFrameCounter == 0 || (memQueryFrameCounter % 10) == 0)
        {
            lastWorkingSetBytes = queryProcessWorkingSetBytes();
        }
        ++memQueryFrameCounter;

        // Fixed-capacity history buffers (zero per-frame heap allocations).
        pushBounded(frameTimeHistoryMs, static_cast<float>(ms));
        pushBounded(fpsHistory, static_cast<float>(framesPerSecond));
        pushBounded(memoryHistoryMb, static_cast<float>(getWorkingSetMb()));
    }

    void Profiler::reset()
    {
        frameTimes.clear();
        frameTimeHistoryMs.clear();
        fpsHistory.clear();
        gpuTimeHistoryMs.clear();
        memoryHistoryMb.clear();

        accumulatedFrameTimeSeconds = 0.0;
        framesPerSecond = 0.0;
        lastFrameTimeMilliseconds = 0.0;
        minFrameTimeMilliseconds = 0.0;
        maxFrameTimeMilliseconds = 0.0;
        lastWorkingSetBytes = 0;
        memQueryFrameCounter = 0;

        renderStats = RenderStats{};
        physicsTimeMs = 0.0;
        renderTimeMs = 0.0;
        uiTimeMs = 0.0;
        sceneUpdateTimeMs = 0.0;
        assetLoadTimeMs = 0.0;
    }

    double Profiler::getFPS() const noexcept { return framesPerSecond; }
    double Profiler::getFrameTimeMs() const noexcept { return lastFrameTimeMilliseconds; }

    double Profiler::getAverageFrameTimeMs() const noexcept
    {
        if (frameTimes.empty()) return 0.0;
        return (accumulatedFrameTimeSeconds * 1000.0) / static_cast<double>(frameTimes.size());
    }

    double Profiler::getMinFrameTimeMs() const noexcept { return minFrameTimeMilliseconds; }
    double Profiler::getMaxFrameTimeMs() const noexcept { return maxFrameTimeMilliseconds; }

    std::uint64_t Profiler::getWorkingSetBytes() const noexcept { return lastWorkingSetBytes; }
    double Profiler::getWorkingSetMb() const noexcept
    {
        return static_cast<double>(lastWorkingSetBytes) / (1024.0 * 1024.0);
    }

    std::size_t Profiler::getSampleCount() const noexcept { return frameTimes.size(); }

    const std::vector<float>& Profiler::getFrameTimeHistory() const noexcept { return frameTimeHistoryMs; }
    const std::vector<float>& Profiler::getFpsHistory() const noexcept { return fpsHistory; }
    const std::vector<float>& Profiler::getGpuTimeHistory() const noexcept { return gpuTimeHistoryMs; }
    const std::vector<float>& Profiler::getMemoryHistoryMb() const noexcept { return memoryHistoryMb; }

    void Profiler::setRenderStats(const RenderStats& stats) noexcept
    {
        renderStats = stats;
        // Record ONLY genuine GPU timer samples (0.0f if unavailable/pending — never CPU fallback!).
        if (stats.gpuTimerSupported && stats.gpuSampleValid &&
            std::isfinite(stats.gpuFrameMs) && stats.gpuFrameMs >= 0.0)
        {
            pushBounded(gpuTimeHistoryMs, static_cast<float>(stats.gpuFrameMs));
        }
    }

    const RenderStats& Profiler::getRenderStats() const noexcept { return renderStats; }

    void Profiler::setPhysicsTimeMs(double ms) noexcept { physicsTimeMs = (std::isfinite(ms) && ms >= 0.0) ? ms : 0.0; }
    double Profiler::getPhysicsTimeMs() const noexcept { return physicsTimeMs; }

    void Profiler::setRenderTimeMs(double ms) noexcept { renderTimeMs = (std::isfinite(ms) && ms >= 0.0) ? ms : 0.0; }
    double Profiler::getRenderTimeMs() const noexcept { return renderTimeMs; }

    void Profiler::setUiTimeMs(double ms) noexcept { uiTimeMs = (std::isfinite(ms) && ms >= 0.0) ? ms : 0.0; }
    double Profiler::getUiTimeMs() const noexcept { return uiTimeMs; }

    void Profiler::setSceneUpdateTimeMs(double ms) noexcept { sceneUpdateTimeMs = (std::isfinite(ms) && ms >= 0.0) ? ms : 0.0; }
    double Profiler::getSceneUpdateTimeMs() const noexcept { return sceneUpdateTimeMs; }

    void Profiler::setAssetLoadTimeMs(double ms) noexcept { assetLoadTimeMs = (std::isfinite(ms) && ms >= 0.0) ? ms : 0.0; }
    double Profiler::getAssetLoadTimeMs() const noexcept { return assetLoadTimeMs; }
}
