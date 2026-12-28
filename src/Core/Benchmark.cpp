#include "horizon/Core/Benchmark.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace horizon
{
    namespace
    {
        std::string jsonEscape(const std::string& s)
        {
            std::string out;
            out.reserve(s.size());
            for (char c : s)
            {
                if (c == '"' || c == '\\') { out.push_back('\\'); out.push_back(c); }
                else if (c == '\n') out += "\\n";
                else if (c == '\r') out += "\\r";
                else if (c == '\t') out += "\\t";
                else out.push_back(c);
            }
            return out;
        }
    }

    const char* benchmarkScenarioToString(BenchmarkScenario s) noexcept
    {
        switch (s)
        {
        case BenchmarkScenario::Empty: return "Empty";
        case BenchmarkScenario::Locomotive55Mesh: return "Locomotive55Mesh";
        case BenchmarkScenario::LargeObjectCount: return "LargeObjectCount";
        case BenchmarkScenario::TextureHeavy: return "TextureHeavy";
        case BenchmarkScenario::MaterialHeavy: return "MaterialHeavy";
        }
        return "Unknown";
    }

    std::string BenchmarkResult::csvHeader()
    {
        return "Scenario,Preset,Viewport,VSync,VSyncLimitedSuspected,GpuTimerSupported,"
               "WarmupFrames,MeasuredFrames,StartupSpikeMs,"
               "AvgFPS,MinFPS,MaxFPS,AvgCpuMs,MinCpuMs,MaxCpuMs,"
               "AvgGpuMs,MinGpuMs,MaxGpuMs,AvgDrawCalls,AvgTriangles,Objects,PeakWorkingSetMB";
    }

    std::string BenchmarkResult::toCsvRow() const
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(3)
            << scenarioName << ","
            << presetName << ","
            << viewportWidth << "x" << viewportHeight << ","
            << (vsyncEnabled ? "true" : "false") << ","
            << (vsyncLimitedSuspected ? "true" : "false") << ","
            << (gpuTimerSupported ? "true" : "false") << ","
            << warmupFrames << ","
            << measuredFrames << ","
            << startupSpikeMs << ","
            << avgFps << "," << minFps << "," << maxFps << ","
            << avgCpuMs << "," << minCpuMs << "," << maxCpuMs << ","
            << avgGpuMs << "," << minGpuMs << "," << maxGpuMs << ","
            << avgDrawCalls << "," << avgTriangles << "," << objectCount << ","
            << peakWorkingSetMb;
        return oss.str();
    }

    std::string BenchmarkResult::toJson() const
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(3);
        oss << "  {\n"
            << "    \"scenario\": \"" << jsonEscape(scenarioName) << "\",\n"
            << "    \"preset\": \"" << jsonEscape(presetName) << "\",\n"
            << "    \"gpuRenderer\": \"" << jsonEscape(gpuRenderer) << "\",\n"
            << "    \"viewport\": \"" << viewportWidth << "x" << viewportHeight << "\",\n"
            << "    \"vsyncEnabled\": " << (vsyncEnabled ? "true" : "false") << ",\n"
            << "    \"vsyncLimitedSuspected\": " << (vsyncLimitedSuspected ? "true" : "false") << ",\n"
            << "    \"gpuTimerSupported\": " << (gpuTimerSupported ? "true" : "false") << ",\n"
            << "    \"warmupFrames\": " << warmupFrames << ",\n"
            << "    \"measuredFrames\": " << measuredFrames << ",\n"
            << "    \"startupSpikeMs\": " << startupSpikeMs << ",\n"
            << "    \"avgFps\": " << avgFps << ",\n"
            << "    \"minFps\": " << minFps << ",\n"
            << "    \"maxFps\": " << maxFps << ",\n"
            << "    \"avgCpuMs\": " << avgCpuMs << ",\n"
            << "    \"minCpuMs\": " << minCpuMs << ",\n"
            << "    \"maxCpuMs\": " << maxCpuMs << ",\n"
            << "    \"avgGpuMs\": " << avgGpuMs << ",\n"
            << "    \"minGpuMs\": " << minGpuMs << ",\n"
            << "    \"maxGpuMs\": " << maxGpuMs << ",\n"
            << "    \"avgDrawCalls\": " << avgDrawCalls << ",\n"
            << "    \"avgTriangles\": " << avgTriangles << ",\n"
            << "    \"objectCount\": " << objectCount << ",\n"
            << "    \"peakWorkingSetMb\": " << peakWorkingSetMb << "\n"
            << "  }";
        return oss.str();
    }

    void BenchmarkSession::start(
        BenchmarkScenario scenario,
        std::size_t warmupCount,
        std::size_t measureCount,
        const std::string& presetName,
        const std::string& gpuRenderer,
        int viewportW,
        int viewportH,
        bool vsyncOn,
        bool gpuTimerOk
    )
    {
        activeScenario = scenario;
        warmupTarget = warmupCount;
        measureTarget = std::max<std::size_t>(1, measureCount);
        warmupSeen = 0;
        startupSpikeMs = 0.0;
        samples.clear();
        samples.reserve(measureTarget);

        lastResult = BenchmarkResult{};
        lastResult.scenarioName = benchmarkScenarioToString(scenario);
        lastResult.presetName = presetName;
        lastResult.gpuRenderer = gpuRenderer;
        lastResult.viewportWidth = viewportW;
        lastResult.viewportHeight = viewportH;
        lastResult.vsyncEnabled = vsyncOn;
        lastResult.gpuTimerSupported = gpuTimerOk;

        running = true;
        complete = false;
    }

    void BenchmarkSession::cancel()
    {
        running = false;
        complete = false;
        samples.clear();
    }

    void BenchmarkSession::recordFrame(const BenchmarkSample& sample)
    {
        if (!running) return;
        if (!std::isfinite(sample.cpuFrameMs) || sample.cpuFrameMs <= 0.0) return;

        if (warmupSeen < warmupTarget)
        {
            startupSpikeMs = std::max(startupSpikeMs, sample.cpuFrameMs);
            ++warmupSeen;
            return;
        }

        samples.push_back(sample);
        if (samples.size() >= measureTarget)
        {
            finalize();
        }
    }

    void BenchmarkSession::finalize()
    {
        running = false;
        complete = true;
        lastResult.warmupFrames = warmupSeen;
        lastResult.measuredFrames = samples.size();
        lastResult.startupSpikeMs = startupSpikeMs;

        if (samples.empty()) return;

        double sumCpu = 0.0, minCpu = samples[0].cpuFrameMs, maxCpu = samples[0].cpuFrameMs;
        double sumGpu = 0.0, minGpu = 0.0, maxGpu = 0.0;
        std::size_t gpuCount = 0;
        std::size_t sumDraws = 0, sumTris = 0;
        double peakMem = 0.0;

        for (const auto& s : samples)
        {
            sumCpu += s.cpuFrameMs;
            minCpu = std::min(minCpu, s.cpuFrameMs);
            maxCpu = std::max(maxCpu, s.cpuFrameMs);
            sumDraws += s.drawCalls;
            sumTris += s.triangles;
            peakMem = std::max(peakMem, s.workingSetMb);
            lastResult.objectCount = std::max(lastResult.objectCount, s.objectCount);

            if (s.gpuValid && std::isfinite(s.gpuFrameMs) && s.gpuFrameMs >= 0.0)
            {
                if (gpuCount == 0) { minGpu = s.gpuFrameMs; maxGpu = s.gpuFrameMs; }
                else { minGpu = std::min(minGpu, s.gpuFrameMs); maxGpu = std::max(maxGpu, s.gpuFrameMs); }
                sumGpu += s.gpuFrameMs;
                ++gpuCount;
            }
        }

        const double n = static_cast<double>(samples.size());
        lastResult.avgCpuMs = sumCpu / n;
        lastResult.minCpuMs = minCpu;
        lastResult.maxCpuMs = maxCpu;
        lastResult.avgFps = (lastResult.avgCpuMs > 0.0) ? (1000.0 / lastResult.avgCpuMs) : 0.0;
        lastResult.minFps = (maxCpu > 0.0) ? (1000.0 / maxCpu) : 0.0;
        lastResult.maxFps = (minCpu > 0.0) ? (1000.0 / minCpu) : 0.0;

        if (gpuCount > 0)
        {
            lastResult.avgGpuMs = sumGpu / static_cast<double>(gpuCount);
            lastResult.minGpuMs = minGpu;
            lastResult.maxGpuMs = maxGpu;
        }
        lastResult.avgDrawCalls = sumDraws / samples.size();
        lastResult.avgTriangles = sumTris / samples.size();
        lastResult.peakWorkingSetMb = peakMem;

        // Detect VSync-limited frame pacing (e.g. steady 60 Hz or 120 Hz lock while GPU < 80% of budget).
        if (lastResult.vsyncEnabled && gpuCount > 0 && lastResult.avgCpuMs > 0.0)
        {
            const bool near60 = std::fabs(lastResult.avgFps - 60.0) < 3.5;
            const bool near120 = std::fabs(lastResult.avgFps - 120.0) < 6.0;
            const bool near144 = std::fabs(lastResult.avgFps - 144.0) < 7.0;
            if ((near60 || near120 || near144) && lastResult.avgGpuMs < lastResult.avgCpuMs * 0.85)
            {
                lastResult.vsyncLimitedSuspected = true;
            }
        }

        history.push_back(lastResult);
    }

    bool BenchmarkSession::exportResultsCsv(
        const std::vector<BenchmarkResult>& results,
        const std::filesystem::path& path,
        std::string* errorMessage
    )
    {
        std::error_code ec;
        if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), ec);
        std::ofstream f(path, std::ios::out | std::ios::trunc);
        if (!f.is_open())
        {
            if (errorMessage) *errorMessage = "Could not open benchmark CSV file: " + path.string();
            return false;
        }
        f << BenchmarkResult::csvHeader() << "\n";
        for (const auto& r : results) f << r.toCsvRow() << "\n";
        f.flush();
        if (!f.good())
        {
            if (errorMessage) *errorMessage = "Failed writing benchmark CSV file.";
            return false;
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }

    bool BenchmarkSession::exportResultsJson(
        const std::vector<BenchmarkResult>& results,
        const std::filesystem::path& path,
        std::string* errorMessage
    )
    {
        std::error_code ec;
        if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), ec);
        std::ofstream f(path, std::ios::out | std::ios::trunc);
        if (!f.is_open())
        {
            if (errorMessage) *errorMessage = "Could not open benchmark JSON file: " + path.string();
            return false;
        }
        f << "[\n";
        for (std::size_t i = 0; i < results.size(); ++i)
        {
            f << results[i].toJson();
            if (i + 1 < results.size()) f << ",";
            f << "\n";
        }
        f << "]\n";
        f.flush();
        if (!f.good())
        {
            if (errorMessage) *errorMessage = "Failed writing benchmark JSON file.";
            return false;
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }
}
