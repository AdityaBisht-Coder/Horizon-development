/**
 * @file Profiler.hpp
 * @brief Frame timing, GPU/memory counters, RenderStats, and scoped timing helpers.
 */
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

namespace horizon
{
    /// @brief Per-frame rendering, culling, instancing, GPU timer, and memory counters.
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

    /// @brief Collects rolling frame metrics, subsystem durations, and bounded plot histories.
    class Profiler
    {
    public:
        /// @brief Upper bound on retained history samples per graph buffer.
        static constexpr std::size_t kMaxHistoryCapacity = 360;

        /**
         * @brief Constructs a profiler with the given rolling FPS window and history capacity.
         * @param rollingWindowSeconds Duration of the rolling average window in seconds.
         * @param maxHistorySamples Maximum number of plotted samples retained.
         */
        explicit Profiler(
            double rollingWindowSeconds = 1.0,
            std::size_t maxHistorySamples = 180
        );

        /// @brief Records one frame duration in seconds and refreshes rolling stats.
        void recordFrame(double frameTimeSeconds);
        /// @brief Clears accumulated timings and history buffers.
        void reset();

        /// @brief Updates the active plot history length (clamped to kMaxHistoryCapacity).
        void setHistoryLength(std::size_t len);
        /// @brief Returns the configured plot history length.
        std::size_t getHistoryLength() const noexcept;

        /// @brief Returns rolling frames per second.
        double getFPS() const noexcept;
        /// @brief Returns the most recent frame time in milliseconds.
        double getFrameTimeMs() const noexcept;
        /// @brief Returns average frame time across the rolling window in milliseconds.
        double getAverageFrameTimeMs() const noexcept;
        /// @brief Returns minimum frame time across the rolling window in milliseconds.
        double getMinFrameTimeMs() const noexcept;
        /// @brief Returns maximum frame time across the rolling window in milliseconds.
        double getMaxFrameTimeMs() const noexcept;
        /// @brief Returns process working set memory in megabytes.
        double getWorkingSetMb() const noexcept;
        /// @brief Returns process working set memory in bytes.
        std::uint64_t getWorkingSetBytes() const noexcept;

        /// @brief Returns the number of samples in the current rolling window.
        std::size_t getSampleCount() const noexcept;

        /// @brief Returns frame time history in milliseconds.
        const std::vector<float>& getFrameTimeHistory() const noexcept;
        /// @brief Returns frames-per-second history.
        const std::vector<float>& getFpsHistory() const noexcept;
        /// @brief Returns async GPU frame duration history in milliseconds.
        const std::vector<float>& getGpuTimeHistory() const noexcept;
        /// @brief Returns process working set history in megabytes.
        const std::vector<float>& getMemoryHistoryMb() const noexcept;

        /// @brief Stores the latest renderer statistics snapshot.
        void setRenderStats(const RenderStats& stats) noexcept;
        /// @brief Returns the latest renderer statistics snapshot.
        const RenderStats& getRenderStats() const noexcept;

        /// @brief Sets measured physics step time in milliseconds.
        void setPhysicsTimeMs(double ms) noexcept;
        /// @brief Returns measured physics step time in milliseconds.
        double getPhysicsTimeMs() const noexcept;

        /// @brief Sets measured CPU render submission time in milliseconds.
        void setRenderTimeMs(double ms) noexcept;
        /// @brief Returns measured CPU render submission time in milliseconds.
        double getRenderTimeMs() const noexcept;

        /// @brief Sets measured Dear ImGui UI build/draw time in milliseconds.
        void setUiTimeMs(double ms) noexcept;
        /// @brief Returns measured Dear ImGui UI build/draw time in milliseconds.
        double getUiTimeMs() const noexcept;

        /// @brief Sets measured scene/script update time in milliseconds.
        void setSceneUpdateTimeMs(double ms) noexcept;
        /// @brief Returns measured scene/script update time in milliseconds.
        double getSceneUpdateTimeMs() const noexcept;

        /// @brief Sets measured asset loading time in milliseconds.
        void setAssetLoadTimeMs(double ms) noexcept;
        /// @brief Returns measured asset loading time in milliseconds.
        double getAssetLoadTimeMs() const noexcept;

        /// @brief Queries exact process working set size from the OS (Win32 GetProcessMemoryInfo).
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

    /// @brief RAII timer writing elapsed steady-clock milliseconds to a target reference on destruction.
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
