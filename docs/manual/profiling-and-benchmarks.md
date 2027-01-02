# Profiling & Benchmarking

[← Projects & Export](projects-and-export.md) · [Docs Index](../index.md) · Next: [Architecture Overview](../architecture/overview.md)

## Profiler Tab (`include/horizon/Core/Profiler.hpp`)

Horizon Studio's **Profiler** tab provides live, non-blocking diagnostics designed to identify real bottlenecks on integrated and discrete GPUs:
- **2×2 Live History Graphs:** FPS, CPU Frame ms, GPU Frame ms, and RAM Working Set (up to `360` samples, frame 0 skipped and `< 1 µs` noise filtered).
- **Render Stats (`RenderStats`):** `objectCount`, `visibleObjectCount`, `culledObjects`, `drawCalls`, `instancedDrawCalls`, `vertexCount`, `triangleCount`, `totalInstances`/`visibleInstances`/`culledInstances`, `lodCounts[4]`, `cpuSubmitMs`, `activeLightCount`, **`droppedPointLights`**, `redundantTexBindsSkipped`, `redundantVaoBindsSkipped`, and estimated mesh/texture bytes.
- **Physics Stats (`PhysicsStats`):** `totalBodies`, `broadphaseCandidatePairs`, `allPairsBaseline`, `narrowphaseTests`, `collisionsDetected`, and `stepTimeMs`.
- **Quality Presets:** `Very Low`, `Low`, `Medium` (default), `High`, `Custom` — adjust shadow map size, max point lights, render scale `[0.5, 1.0]`, LOD bias, and vegetation density live.

## Non-Blocking Async GPU Timer (`GpuTimerRing`)

Implemented in `include/horizon/Renderer/GpuTimer.hpp`:
- Uses a **4-slot `GL_TIME_ELAPSED` ring buffer** (`kRingSize = 4`) for sequential, **non-nested** passes: **`Shadow`** and **`Main`**.
- Polls strictly with `GL_QUERY_RESULT_AVAILABLE` — **never blocks** the GPU and **never substitutes CPU frame time for GPU time**.
- When unsupported by a driver, `gpuTimerSupported` and `gpuSampleValid` are reported honestly as `false`.

## Reproducible Automated Benchmarking (`--run-benchmarks`)

Implemented via `BenchmarkSession` (`include/horizon/Core/Benchmark.hpp`):

```powershell
.\build\release_nofmod\Horizon.exe --run-benchmarks out\benchmarks\my_run
```

Executes 5 real-GPU scenarios (`Empty`, `Locomotive55Mesh`, `LargeObjectCount`, `TextureHeavy`, `MaterialHeavy`):
- Separates warm-up frames (default `15`) from measured frames (default `120`) and tracks `startupSpikeMs`.
- Flags `vsyncLimitedSuspected` when VSync caps FPS.
- Exports both **CSV** and **JSON** summaries including `avgFps`/`minFps`/`maxFps`, CPU & GPU ms stats, draw calls, triangles, object count, and peak working-set MB.
- Restores the original world cleanly after finishing.

See [Tutorial 3 — Audio Playback & Profiling a Scene](../tutorials/03-audio-and-profiling.md) for a step-by-step walkthrough.
