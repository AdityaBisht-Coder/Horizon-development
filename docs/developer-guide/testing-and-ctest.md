# Testing & CTest Guide

Horizon Engine `v0.39.2` registers **39 CTest suites** in `CMakeLists.txt`. Automated tests run against compiled C++ targets without manual editor clicking and verify math, serialization, assets, rendering, physics, Jolt runtime integration, vehicle subsystems, audio, scripting, and procedural world generation.

---

## 1. Building & Running Tests

Always build the **full** CMake build directory before running `ctest`:

```powershell
# Build all targets (engine + all test executables) in Release
cmake --build build/release --config Release

# Run the entire suite with failure details
ctest --test-dir build/release --output-on-failure
```

> **Common pitfall (`Not Run`):** If you built only `--target Horizon` (for example in `build/release_nofmod`), `ctest` will report most suites as `Not Run` because the test binaries were never compiled. Build all targets in the test directory before running `ctest`.

### Running a single test or subset

```powershell
# Match exact test name
ctest --test-dir build/release -R "^AssetPipelineTest$" --output-on-failure

# Run all Jolt-related tests
ctest --test-dir build/release -R "Jolt" --output-on-failure

# List all registered tests without executing them
ctest --test-dir build/release -N
```

### Debug builds

```powershell
cmake --build build/debug --config Debug
ctest --test-dir build/debug --output-on-failure
```

---

## 2. Complete Registered Test Suite (39 Suites)

### Core, Editor, Stability & Project Systems (12)

| Test Name | Focus |
| --- | --- |
| `MathTest` | Vector/matrix/transform math primitives |
| `CameraTest` | Camera projection, orbit, pan, zoom, and bounds |
| `ProfilerTest` | Frame metrics, counters, and history ring |
| `ProfilerAdvancedTest` | Extended render/physics stats and export data |
| `StabilityV37Test` | v0.37 reliability and failure-path guards |
| `ProjectOpenHotfixTest` | Transactional project open and registry-save failure preservation |
| `SceneSerializerTest` | `HORIZON_SCENE` v1/v2 round-trip serialization |
| `SceneStorageTest` | Scene storage and path handling |
| `EditorStabilityTest` | Editor workflow stability and recovery checks |
| `EditorRefinementTest` | Hierarchy, Inspector, and workspace layout persistence |
| `WorldAndGameTest` | Entity lifecycle, tombstones, and gameplay loop integration |
| `ProjectAndSystemsTest` | Project config, build pipeline, and system integration |

### Assets, Materials, Rendering & Viewport (7)

| Test Name | Focus |
| --- | --- |
| `AssetsTest` | Core asset loading and lookup |
| `AssetPipelineTest` | `AssetRegistry` v2 GUIDs, rename/move, duplicate hashes, reimport |
| `MaterialAssetTest` | `.hmat` (`HORIZON_MATERIAL 1`) persistence and PBR slot binding |
| `GltfV372Test` | glTF 2.0 / GLB import, hierarchy, and material handling |
| `RenderingV380Test` | Frustum culling, fog, LOD groups, and rendering foundations |
| `EnvV375Test` | Environment, showcase integration, and regression checks |
| `ViewportInteractionTest` | Ray picking, multi-selection, and gizmo interaction |

### Animation & Camera (2)

| Test Name | Focus |
| --- | --- |
| `AnimationAndCameraV373Test` | `AnimationSystem` curves, skinning math, and camera helpers |
| `Phase6CameraAndV05Test` | Advanced camera modes and rig helpers |

### Physics, Jolt & Vehicle Systems (10)

| Test Name | Focus |
| --- | --- |
| `PhysicsTest` | Built-in broadphase/narrowphase, raycasts, overlaps, and layers |
| `VehiclePhysicsV390Test` | Custom vehicle drivetrain, suspension, and tire model |
| `JoltPhysicsTest` | Jolt Physics `v5.7.0` wrapper and backend checks |
| `JoltRuntimeTest` | Runtime backend dispatch (`horizon` vs `jolt`) |
| `JoltTractionTest` | Tire traction, slip, and grip curves on Jolt |
| `JoltSuspensionDynamicsTest` | Suspension compression, damping, and weight transfer |
| `VehicleAnimationTest` | Vehicle part rig bindings and rest-pose constraints |
| `VehicleLightingTest` | Vehicle lighting controller state transitions |
| `VehicleVfxTest` | Physics-driven tire smoke, skid, and dust effect state |
| `VehicleHudTest` | Vehicle telemetry HUD/gauge data mapping |

### Audio & FMOD (5)

| Test Name | Focus |
| --- | --- |
| `AudioTest` | Core `AudioEngine` playback, channels, and clipping limits |
| `AudioAndMemoryV374Test` | Audio streaming/decoding and memory budgeting |
| `VehicleAudioTest` | Telemetry-driven vehicle audio parameter controller |
| `Phase11AudioAndPhysicsTest` | Integrated audio and physics behavior |
| `HybridAudioBackendTest` | `IAudioBackend` contract, built-in backend, and optional FMOD |

### Scripting & World Generation (3)

| Test Name | Focus |
| --- | --- |
| `ScriptingTest` | `DotNetHost`, `ScriptCompiler`, `ScriptEngine` ABI v4, hot-reload |
| `ProceduralWorldTest` | Deterministic terrain chunks, biomes, and road network |
| `MapRegistryAndCityTest` | Map registry discovery and environment loading |

*(Total: 12 + 7 + 2 + 10 + 5 + 3 = **39** CTest suites.)*

---

## 3. Environment-Dependent Behavior

- **`ScriptingTest`:** Requires a compatible x64 `.NET 8+` runtime (`hostfxr.dll`) and Roslyn compiler. When running in environments without `.NET`, verify that the test harness reports a clear skip/status rather than assuming scripting coverage passed.
- **OpenGL & GPU tests:** Interactive rendering checks require a working OpenGL 3.3 Core context. On headless CI runners without a GPU, run non-GPU unit tests or configure the software/virtual context supported by the runner (see `.github/workflows/ci.yml`).
- **FMOD tests (`HybridAudioBackendTest`):** Default builds set `HORIZON_ENABLE_FMOD=OFF` and exercise the built-in backend and interface contract. Real FMOD Studio SDK validation runs only when configured with `-DHORIZON_ENABLE_FMOD=ON -DHORIZON_FMOD_SDK_ROOT=<path>`.

---

## Related Guides

- [Building from Source](../getting-started/building-from-source.md)
- [Extending Horizon Engine (C++20)](cpp-extension.md)
- [Profiling & Benchmarks](../manual/profiling-and-benchmarks.md)
- [Troubleshooting](../troubleshooting.md)
