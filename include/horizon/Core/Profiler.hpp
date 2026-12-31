#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

namespace horizon
{
    struct RenderStats
    {
        // Exact frame counts
        std::size_t objectCount = 0;
        std::size_t visibleObjectCount = 0;
        std::size_t drawCalls = 0;
        std::size_t vertexCount = 0;
        std::size_t triangleCount = 0;
        std::size_t meshCacheCount = 0;
        std::size_t textureCacheCount = 0;
        std::size_t activeLightCount = 0;
        std::size_t droppedPointLights = 0;

        // v0.38+: Frustum culling, GPU instancing, LOD & CPU submission metrics
        std::size_t culledObjects = 0;
        std::size_t totalInstances = 0;
        std::size_t visibleInstances = 0;
        std::size_t culledInstances = 0;
        std::size_t instancedDrawCalls = 0;
        std::size_t lodCounts[4] = { 0, 0, 0, 0 };
        double cpuSubmitMs = 0.0;

        // Evidence-based GL state cache stats (v0.36+)
        std::size_t redundantTexBindsSkipped = 0;
        std::size_t redundantVaoBindsSkipped = 0;

        // Estimated GPU memory usage (computed from pixel dimensions & vertex buffers)
        std::uint64_t estimatedTextureBytes = 0;
        std::uint64_t estimatedMeshBytes = 0;

        // True async OpenGL GL_TIME_ELAPSED timings (never substituted with CPU time!)
        bool gpuTimerSupported = false;
        bool gpuSampleValid = false;
        double gpuShadowMs = 0.0;
        double gpuMainMs = 0.0;
        double gpuFrameMs = 0.0;
    };

    class Profiler
    {
    public:
        static constexpr std::size_t kMaxHistoryCapacity = 360;

        explicit Profiler(
            double rollingWindowSeconds = 1.0,
            std::size_t maxHistorySamples = 180
        );

        void recordFrame(double frameTimeSeconds);
        void reset();

        void setHistoryLength(std::size_t len);
        std::size_t getHistoryLength() const noexcept;

        double getFPS() const noexcept;
        double getFrameTimeMs() const noexcept;
        double getAverageFrameTimeMs() const noexcept;
        double getMinFrameTimeMs() const noexcept;
        double getMaxFrameTimeMs() const noexcept;
        double getWorkingSetMb() const noexcept;
        std::uint64_t getWorkingSetBytes() const noexcept;

        std::size_t getSampleCount() const noexcept;

        // Contiguous float arrays sized up to historyLength (zero per-frame heap allocations).
        const std::vector<float>& getFrameTimeHistory() const noexcept;
        const std::vector<float>& getFpsHistory() const noexcept;
        const std::vector<float>& getGpuTimeHistory() const noexcept;
        const std::vector<float>& getMemoryHistoryMb() const noexcept;

        void setRenderStats(const RenderStats& stats) noexcept;
        const RenderStats& getRenderStats() const noexcept;

        void setPhysicsTimeMs(double ms) noexcept;
        double getPhysicsTimeMs() const noexcept;

        void setRenderTimeMs(double ms) noexcept;
        double getRenderTimeMs() const noexcept;

        void setUiTimeMs(double ms) noexcept;
        double getUiTimeMs() const noexcept;

        void setSceneUpdateTimeMs(double ms) noexcept;
        double getSceneUpdateTimeMs() const noexcept;

        void setAssetLoadTimeMs(double ms) noexcept;
        double getAssetLoadTimeMs() const noexcept;

        // Queries exact process working set via OS API (Win32 GetProcessMemoryInfo).
        static std::uint64_t queryProcessWorkingSetBytes() noexcept;

    private:
        void pushBounded(std::vector<float>& buf, float value);

        double rollingWindowSeconds;
        std::size_t maxHistorySamples;

        std::deque<double> frameTimes;
        std::vector<float> frameTimeHistoryMs;
        std::vector<float> fpsHistory;
        std::vector<float> gpuTimeHistoryMs;
        std::vector<float> memoryHistoryMb;

        double accumulatedFrameTimeSeconds = 0.0;
        double framesPerSecond = 0.0;
        double lastFrameTimeMilliseconds = 0.0;
        double minFrameTimeMilliseconds = 0.0;
        double maxFrameTimeMilliseconds = 0.0;
        std::uint64_t lastWorkingSetBytes = 0;
        std::size_t memQueryFrameCounter = 0;

        RenderStats renderStats{};
        double physicsTimeMs = 0.0;
        double renderTimeMs = 0.0;
        double uiTimeMs = 0.0;
        double sceneUpdateTimeMs = 0.0;
        double assetLoadTimeMs = 0.0;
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
