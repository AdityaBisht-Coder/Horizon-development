#include "horizon/Core/Benchmark.hpp"
#include "horizon/Core/Profiler.hpp"
#include "horizon/Editor/EditorPreferences.hpp"
#include "horizon/Renderer/GraphicsSettings.hpp"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace
{
    int gFailures = 0;

    void check(bool cond, const char* msg)
    {
        if (!cond)
        {
            std::cerr << "[FAIL] " << msg << "\n";
            ++gFailures;
        }
    }

    bool near(double a, double b, double eps = 1e-2)
    {
        return std::fabs(a - b) <= eps;
    }
}

int main()
{
    // 1) Fixed ring buffers, configurable history (60 / 180 / 360), min/max/avg, OS working set.
    {
        horizon::Profiler prof(2.0, 60);
        check(prof.getHistoryLength() == 60, "Initial history length 60");
        for (int i = 0; i < 100; ++i)
        {
            prof.recordFrame(0.016); // ~62.5 FPS
        }
        check(prof.getFrameTimeHistory().size() == 60, "CPU history capped at 60");
        check(prof.getFpsHistory().size() == 60, "FPS history capped at 60");
        check(prof.getMemoryHistoryMb().size() == 60, "Memory history capped at 60");
        check(near(prof.getFPS(), 62.5, 0.5), "FPS matches 1/0.016");
        check(near(prof.getAverageFrameTimeMs(), 16.0, 0.1), "Avg frame ms accurate");
#ifdef _WIN32
        check(prof.getWorkingSetBytes() > 0 && prof.getWorkingSetMb() > 0.1, "Exact Win32 working set > 0");
#endif

        prof.setHistoryLength(180);
        check(prof.getHistoryLength() == 180, "Resizes history limit to 180");
        prof.setHistoryLength(360);
        for (int i = 0; i < 400; ++i) prof.recordFrame(0.008);
        check(prof.getFrameTimeHistory().size() == 360, "CPU history capped at 360");
        check(near(prof.getMinFrameTimeMs(), 8.0, 0.1), "Min frame ms updated");
        check(near(prof.getMaxFrameTimeMs(), 16.0, 0.1), "Max frame ms preserved");

        prof.setHistoryLength(60);
        check(prof.getFrameTimeHistory().size() == 60, "Trimming to 60 keeps latest samples");
    }

    // 2) GPU timer unsupported / pending fallback NEVER substitutes CPU time!
    {
        horizon::Profiler prof;
        horizon::RenderStats unsupported;
        unsupported.gpuTimerSupported = false;
        unsupported.gpuSampleValid = false;
        unsupported.gpuFrameMs = 99.0; // must be ignored!
        prof.setRenderStats(unsupported);
        check(prof.getGpuTimeHistory().empty(), "Unsupported GPU timer records 0 samples (no CPU fake)");

        horizon::RenderStats pending;
        pending.gpuTimerSupported = true;
        pending.gpuSampleValid = false;
        pending.gpuFrameMs = 12.5; // must be ignored until valid!
        prof.setRenderStats(pending);
        check(prof.getGpuTimeHistory().empty(), "Pending GPU timer does not record stale value");

        horizon::RenderStats valid;
        valid.gpuTimerSupported = true;
        valid.gpuSampleValid = true;
        valid.gpuShadowMs = 1.2;
        valid.gpuMainMs = 2.8;
        valid.gpuFrameMs = 4.0;
        prof.setRenderStats(valid);
        check(prof.getGpuTimeHistory().size() == 1 && near(prof.getGpuTimeHistory().front(), 4.0, 0.01),
              "Valid GPU timer sample recorded accurately");
    }

    // 3) Benchmark warm-up vs measurement separation, startup spike, VSync detection, CSV/JSON export.
    {
        horizon::BenchmarkSession bench;
        bench.start(horizon::BenchmarkScenario::Locomotive55Mesh, 5, 10, "Medium", "TestGPU", 1280, 720, true, true);
        check(bench.isRunning() && !bench.isComplete(), "Benchmark starts running");

        // Warm-up frames (with deliberate 85 ms startup spike that MUST NOT skew avg FPS!)
        for (int i = 0; i < 5; ++i)
        {
            horizon::BenchmarkSample s;
            s.cpuFrameMs = (i == 0) ? 85.0 : 20.0;
            s.gpuFrameMs = 5.0;
            s.gpuValid = true;
            bench.recordFrame(s);
        }
        check(bench.isRunning() && bench.getWarmupProgress() == 5 && bench.getMeasureProgress() == 0,
              "Warmup frames separated cleanly");

        // Measurement frames: steady 120 Hz VSync pacing (~8.33 ms) with fast 2.1 ms GPU
        for (int i = 0; i < 10; ++i)
        {
            horizon::BenchmarkSample s;
            s.cpuFrameMs = 8.333;
            s.gpuFrameMs = 2.1;
            s.gpuValid = true;
            s.drawCalls = 56;
            s.triangles = 2400;
            s.objectCount = 56;
            s.workingSetMb = 92.5;
            bench.recordFrame(s);
        }
        check(!bench.isRunning() && bench.isComplete(), "Benchmark finishes after measurement target");
        const auto& r = bench.getLastResult();
        check(r.warmupFrames == 5 && r.measuredFrames == 10, "Warmup/measured counts accurate");
        check(near(r.startupSpikeMs, 85.0, 0.1), "Startup spike tracked separately");
        check(near(r.avgCpuMs, 8.333, 0.05) && near(r.avgFps, 120.0, 1.0), "Startup spike excluded from avg FPS");
        check(near(r.avgGpuMs, 2.1, 0.05), "Avg GPU ms accurate");
        check(r.vsyncLimitedSuspected, "VSync-limited 120 Hz pacing flagged");
        check(r.avgDrawCalls == 56 && r.avgTriangles == 2400, "Draw & tri averages accurate");

        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto dir = std::filesystem::temp_directory_path() / ("horizon_bench_test_" + std::to_string(stamp));
        std::string err;
        check(horizon::BenchmarkSession::exportResultsCsv(bench.getHistory(), dir / "bench.csv", &err), "CSV export succeeds");
        check(horizon::BenchmarkSession::exportResultsJson(bench.getHistory(), dir / "bench.json", &err), "JSON export succeeds");

        std::ifstream cf(dir / "bench.csv");
        std::string csv((std::istreambuf_iterator<char>(cf)), std::istreambuf_iterator<char>());
        check(csv.find("Locomotive55Mesh") != std::string::npos && csv.find("85.000") != std::string::npos,
              "CSV contains scenario & startup spike");

        std::ifstream jf(dir / "bench.json");
        std::string json((std::istreambuf_iterator<char>(jf)), std::istreambuf_iterator<char>());
        check(json.find("\"scenario\": \"Locomotive55Mesh\"") != std::string::npos && json.find("\"vsyncLimitedSuspected\": true") != std::string::npos,
              "JSON contains structured fields");

        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }

    // 4) All 5 Performance Presets + EditorPreferences persistence.
    {
        horizon::GraphicsSettings gs;
        gs.applyPreset(horizon::QualityPreset::VeryLow);
        check(!gs.enableLighting && !gs.enableShadows && gs.renderScale < 0.7f, "VeryLow preset configured");
        gs.applyPreset(horizon::QualityPreset::Low);
        check(gs.enableLighting && !gs.enableShadows && gs.renderScale < 0.9f, "Low preset configured");
        gs.applyPreset(horizon::QualityPreset::Medium);
        check(gs.enablePBR && gs.enableShadows && gs.shadowMapSize == 1024 && near(gs.renderScale, 1.0, 0.01), "Medium preset configured");
        gs.applyPreset(horizon::QualityPreset::High);
        check(gs.enableBloom && gs.shadowMapSize == 2048 && gs.maxPointLights == 8, "High preset configured");
        gs.renderScale = 0.25f;
        gs.applyPreset(horizon::QualityPreset::Custom);
        check(near(gs.renderScale, 0.5, 0.01), "Custom preset clamps renderScale >= 0.5");

        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto prefsFile = std::filesystem::temp_directory_path() / ("horizon_prefs_v36_" + std::to_string(stamp) + ".ini");
        horizon::EditorPreferences prefs;
        prefs.preferredQualityPreset = static_cast<int>(horizon::QualityPreset::Custom);
        prefs.customRenderScale = 0.75f;
        prefs.customShadowMapSize = 512;
        prefs.customEnablePBR = true;
        prefs.customEnableShadows = false;
        prefs.customMaxPointLights = 3;
        prefs.profilerHistoryLength = 360;
        std::string err;
        check(prefs.saveToFile(prefsFile, &err), "Save v0.36 preferences");

        horizon::EditorPreferences loaded;
        check(loaded.loadFromFile(prefsFile, &err), "Load v0.36 preferences");
        check(loaded.preferredQualityPreset == 4 && near(loaded.customRenderScale, 0.75, 0.01) &&
              loaded.customShadowMapSize == 512 && !loaded.customEnableShadows &&
              loaded.customMaxPointLights == 3 && loaded.profilerHistoryLength == 360,
              "Persists Custom preset & profiler history length");

        std::error_code ec;
        std::filesystem::remove(prefsFile, ec);
    }

    if (gFailures == 0)
    {
        std::cout << "ProfilerAdvancedTest PASSED (all checks OK)\n";
        return 0;
    }
    std::cerr << "ProfilerAdvancedTest FAILED (" << gFailures << " error(s))\n";
    return 1;
}
