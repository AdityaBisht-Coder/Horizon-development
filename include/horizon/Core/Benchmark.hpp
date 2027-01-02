/**
 * @file Benchmark.hpp
 * @brief Automated benchmark scenarios, warm-up/measurement session runner, and CSV/JSON export.
 */
#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace horizon
{
    /// @brief Built-in reproducible benchmark scene scenarios.
    enum class BenchmarkScenario
    {
        Empty,            ///< Minimal empty baseline scene.
        Locomotive55Mesh, ///< Multi-mesh textured GLB import stress test.
        LargeObjectCount, ///< High entity/draw-call scene.
        TextureHeavy,     ///< High texture-memory and sampling workload.
        MaterialHeavy     ///< Many unique PBR material switches.
    };

    /// @brief Converts a BenchmarkScenario enum value to its display/export name.
    const char* benchmarkScenarioToString(BenchmarkScenario s) noexcept;

    /// @brief Per-frame measurement recorded during a BenchmarkSession.
    struct BenchmarkSample
    {
        double cpuFrameMs = 0.0;
        double gpuFrameMs = 0.0;
        bool gpuValid = false;
        std::size_t drawCalls = 0;
        std::size_t triangles = 0;
        std::size_t objectCount = 0;
        double workingSetMb = 0.0;
    };

    /// @brief Aggregated statistics for a completed benchmark scenario run.
    struct BenchmarkResult
    {
        std::string scenarioName;
        std::string presetName;
        std::string gpuRenderer;
        int viewportWidth = 0;
        int viewportHeight = 0;
        bool vsyncEnabled = true;
        bool vsyncLimitedSuspected = false;
        bool gpuTimerSupported = false;

        std::size_t warmupFrames = 0;
        std::size_t measuredFrames = 0;
        double startupSpikeMs = 0.0;

        double avgFps = 0.0;
        double minFps = 0.0;
        double maxFps = 0.0;
        double avgCpuMs = 0.0;
        double minCpuMs = 0.0;
        double maxCpuMs = 0.0;
        double avgGpuMs = 0.0;
        double minGpuMs = 0.0;
        double maxGpuMs = 0.0;

        std::size_t avgDrawCalls = 0;
        std::size_t avgTriangles = 0;
        std::size_t objectCount = 0;
        double peakWorkingSetMb = 0.0;

        std::string toCsvRow() const;
        static std::string csvHeader();
        std::string toJson() const;
    };

    /// @brief Stateful runner separating warm-up frames from measured benchmark samples.
    class BenchmarkSession
    {
    public:
        void start(
            BenchmarkScenario scenario,
            std::size_t warmupCount = 15,
            std::size_t measureCount = 120,
            const std::string& presetName = "Medium",
            const std::string& gpuRenderer = {},
            int viewportW = 0,
            int viewportH = 0,
            bool vsyncOn = true,
            bool gpuTimerOk = false
        );

        void cancel();
        bool isRunning() const noexcept { return running; }
        bool isComplete() const noexcept { return complete; }
        BenchmarkScenario getScenario() const noexcept { return activeScenario; }
        std::size_t getWarmupProgress() const noexcept { return warmupSeen; }
        std::size_t getWarmupTarget() const noexcept { return warmupTarget; }
        std::size_t getMeasureProgress() const noexcept { return samples.size(); }
        std::size_t getMeasureTarget() const noexcept { return measureTarget; }

        // Records one frame. Separates warm-up from measurement frames and tracks startup spike.
        void recordFrame(const BenchmarkSample& sample);

        const BenchmarkResult& getLastResult() const noexcept { return lastResult; }
        const std::vector<BenchmarkResult>& getHistory() const noexcept { return history; }
        void clearHistory() { history.clear(); }

        static bool exportResultsCsv(
            const std::vector<BenchmarkResult>& results,
            const std::filesystem::path& path,
            std::string* errorMessage = nullptr
        );
        static bool exportResultsJson(
            const std::vector<BenchmarkResult>& results,
            const std::filesystem::path& path,
            std::string* errorMessage = nullptr
        );

    private:
        void finalize();

        bool running = false;
        bool complete = false;
        BenchmarkScenario activeScenario = BenchmarkScenario::Empty;
        std::size_t warmupTarget = 15;
        std::size_t measureTarget = 120;
        std::size_t warmupSeen = 0;
        double startupSpikeMs = 0.0;
        std::vector<BenchmarkSample> samples;
        BenchmarkResult lastResult;
        std::vector<BenchmarkResult> history;
    };
}
