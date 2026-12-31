# Changelog

All notable changes to Horizon Engine are documented in this file.

## [0.39.2] — Jolt Physics Runtime Connection & Vehicle Dynamics Refinement
- **Live Runtime Backend Dispatch (`ScriptEngine`, `Engine`, `Editor`, CLI):** Connected `HorizonJolt` (pinned Jolt Physics `v5.7.0`, `cf16769bb0ede9c45d57d06068ff0689e9702f5c`) directly to `ScriptEngine` via an isolated PIMPL `JoltRuntimeState` (zero `<Jolt/...>` header leaks into `ScriptEngine.hpp`). Wired `setPhysicsBackend()`, `createVehicleForBackend()`, `destroyVehicle()`, `clearVehicles()`, `stepAllVehicles()`, `syncAllVehiclesToTransforms()`, `collectAllVehicleDebugLines()`, `setSharedGuardrails()`, `setSharedStaticBoxes()`, and all **C-ABI v4** `api.vehicle*` callbacks (`vehicleCreate`, `vehicleDestroy`, `vehicleSetInputs`, `vehicleReset`, `vehicleGetTelemetry`, `vehicleSetAutoTransmission`, `vehicleSetGear`, `vehicleSyncToTransform`, `vehicleStep`).
- **Safety Guarantees:** Horizon Physics remains the **default backend** (`PhysicsBackendType::Horizon`). Switching backends clears previous vehicles to prevent duplicate creation or double simulation. Failures return explicit errors with **zero silent fallback**. Added `--physics horizon|jolt` CLI flag in `src/main.cpp` and updated `Editor.cpp` (`Vehicle Physics & Telemetry`) to display live telemetry and debug wireframes for **both** Horizon and Jolt backends.
- **Compatibility Preserved:** `kScriptingAbiVersion = 4`, `kSceneFormatVersion = 2`, `.hveh` configs, and existing C# scripts remain **100% unchanged and backward-compatible** (zero Jolt types exposed to C#).
- **Vehicle Tuning Refinements (`src/Physics/Jolt/JoltVehicle.cpp`):**
  - **Root-Cause Anti-Roll Bar Unit Fix & Contact-Patch Force Point:** Discovered Jolt `v5.7.0`'s `VehicleConstraint.cpp` passes `mAntiRollBarImpulse = dLen * mStiffness * dt` into `AxisConstraintPart`'s velocity bias (`m/s`), which is multiplied by `mEffectiveMass` (~quarter-vehicle mass) inside the solver — making raw Horizon `N/m` stiffness ~`355×` too rigid (`0.03°` roll in `v0.39.1`). Dividing by quarter-vehicle mass and setting `mEnableSuspensionForcePoint = false` (applying lateral tire impulses at real contact patch), `mSuspensionPreloadLength = 0.0f`, `suspensionFrequencyHz = 1.50f`, and `suspensionDampingRatio = 0.62f` achieved **`3.56°` cornering body roll** at `58.6 km/h`, `108.3 mm` suspension transfer, `y = 0.1567 m` ride height, and **`0.0000 m` stationary oscillation**.
  - **Low-Speed Longitudinal Slip Regularization:** Regularized `JoltVehicle::getTelemetry()` wheel slip using `denom = max(|vLong|, |vWheel|, lowSpeedRegularization)` clamped to `[-2, 2]`, eliminating the `v0.39.1` `687.71` standstill spike (`peakRearSlip = 1.53`, runtime `maxSlip = 0.97`).
  - **Braking & Auto-Reverse Refinement:** Smoothed dry-asphalt slip tail (`0.94`/`0.84`) with mild ABS (`0.96×`, gated above `2.0 m/s`) and a `0.75 s` stationary brake-hold delay before auto-reverse, achieving **`119.8 → 0.0 km/h` in `56.82 m` (`0.97 g`)**.
- **Runtime Integration Testing & Live Validation:** Added **`JoltRuntimeTest`** (27th CTest suite) verifying default Horizon backend, backend switching, duplicate prevention, no fake `VehiclePhysics` wrapper on Jolt, auto-populated `MountainRoad` `MeshShape` + guardrails, acceleration, gear shift, braking, reset, and debug wireframes. Validated live **Horizon Drive** on **Intel Arc 130T** via `video/HorizonDriveShowcase60/tools/horizon_drive_v392.exe --validate --physics jolt --record` (**67.7 FPS** @ `1280×720` with `1,200` instanced pines + `2,400` grass tufts + `220` rocks + real `Jolt` `MeshShape` `0.1026 ms/step` + CoreCLR `.NET 10.0.11` ABI v4), capturing 4 real `1920×1080` PNG screenshots and a verified 12-second H.264 MP4 recording under `documentation/assets/v0392_jolt_runtime/`.

## [0.39.1] — Experimental Jolt Physics v5.7.0 Backend Prototype & Evaluation
- **Pinned Dependency & License:** Integrated official **Jolt Physics `v5.7.0`** (`cf16769bb0ede9c45d57d06068ff0689e9702f5c`, MIT License copied to `third_party/JoltPhysics_LICENSE.txt`) via CMake `FetchContent` behind `-DHORIZON_ENABLE_JOLT=ON` (CPU-only, `/MD` CRT, zero GPU compute bloat, zero LTO conflicts).
- **Isolated `HorizonJolt` Backend (`include/horizon/Physics/Jolt/`, `src/Physics/Jolt/`):** Implemented `JoltPhysicsBackend`, `JoltPhysicsWorld`, `JoltVehicle` (`VehicleConstraint` + `WheeledVehicleController` + `WheelSettingsWV` + `VehicleCollisionTesterRay` / `CastSphere` / `CastCylinder` + `VehicleAntiRollBar` + `OffsetCenterOfMassShape` + dry/wet/gravel/grass/dirt friction surfaces + ABS-aware tire impulse callback), `HorizonJoltDebugRenderer` (`JPH::DebugRendererSimple`), and `JoltPhysicsAdapter` (world triangle `MeshShape` extraction, guardrail walls, hierarchy sync) with zero `<Jolt/...>` header leaks into existing engine headers.
- **Explicit Backend Selection (Default Unchanged):** Added `PhysicsBackendType` (`Horizon` default, `Jolt` experimental) and `SurfaceMaterialType` in `include/horizon/Physics/PhysicsBackend.hpp`; added selector combo in `Editor.cpp` (`Vehicle Physics & Telemetry`) with zero silent fallback if Jolt fails or is compiled out. Existing `v0.39.0` physics and **C-ABI v4** (`kScriptingAbiVersion = 4`) remain **100% intact and untouched**.
- **Testing & A/B Benchmarking:** Added **`JoltPhysicsTest`** (26th CTest suite) and `benchmarks/Physics/Jolt/horizon_jolt_compare.cpp`. On identical dry asphalt at 120 Hz: Jolt achieved **`0.00 mm` stationary oscillation** (vs Horizon `0.17 mm`), `0–100 km/h` in `5.98 s` AWD / `7.22 s` RWD (vs Horizon `4.70 s` AWD), braking `0.90 g` AWD / `0.84 g` RWD (vs Horizon `1.13 g`), **`49 µs` (`0.049 ms`)** real `MountainRoad` + `Terrain` `MeshShape` step time (**98.4 FPS** at `1920×1080` PBR on Intel Arc 130T), and `+1.5–2.3 MB` RAM overhead.
- **Evaluation Verdict:** **CONDITIONAL GO** — Jolt excels in stability, `MeshShape` BVH road collision, multi-surface friction, and active-edge seam robustness; recommend refining suspension force-point roll feel (`0.03°` → `~3–5°`), unifying `ScriptEngine` runtime dispatch for full C# `Vehicle` execution on Jolt, and completing full C# A/B playtesting before switching the default backend.

## [0.39.0] — Vehicle Physics & Dynamics
- **Dedicated `VehiclePhysics` Module (`include/horizon/Physics/VehiclePhysics/`, `src/Physics/VehiclePhysics/`):**
  - `VehicleConfig` (`.hveh` `HORIZON_VEHICLE 1` serializable config with `sanitize()` and `defaultRoadCarConfig()` preset), `VehicleBody` (6-DOF rigid body, `horizon::Quat` orientation, world-space inertia tensor, semi-implicit Euler integration, `prev`/`curr` interpolation snapshots), `VehicleWheelState`, `VehicleSuspension` (independent 4-wheel raycast spring-damper with bump/rebound damping, bump stops, and axle anti-roll bars via `IVehicleSurfaceQuery`), `VehicleTire` (simplified Pacejka Magic Formula, load sensitivity, and **friction-ellipse** combined braking+cornering cap), `VehicleDrivetrain` (interpolated RPM→Nm torque curve, clutch coupling, `FWD`/`RWD`/`AWD`, manual & automatic shifting with hysteresis, front/rear brake bias, handbrake, ABS-ready modulation, wheel lock), and `VehiclePhysics` (**120 Hz** fixed-timestep accumulator, `maxSubSteps = 8`, guardrail segment & static box & vehicle-to-vehicle impulse collisions, debug line collection).
- **Triangle-Mesh Raycasting (`PhysicsWorld::raycastMeshes()`):** Added Möller–Trumbore raycasting against visible world meshes with world-AABB broadphase and descendant ignoring so suspension rays query real roads and terrain.
- **120 Hz Fixed-Step Loop & C# ABI v4:** Wired `fixedUpdateScripts()` + `stepAllVehicles()` inside a 120 Hz fixed-timestep accumulator in `Engine.cpp`; bumped `kScriptingAbiVersion = 4` (append-only, preserving v1–v3 offsets) with `ScriptVehicleTelemetry` (`476 B`, `static_assert` guarded) and safe C# `Vehicle` API in `Horizon.Core.dll` / `Horizon.Runtime.dll`.
- **Editor Telemetry & Debug Wireframes:** Added `Renderer::setDebugLines()` (reusing existing `lineShader` / `dynLineVAO`), `GraphicsSettings::showVehicleDebug`, and a collapsible `Vehicle Physics & Telemetry (v0.39)` section in `Editor.cpp` (`Graphics` tab).
- **Horizon Drive Integration (Zero Spline Movement):** Replaced arcade spline advancement in `HorizonDriveController.cs` with live 120 Hz `VehiclePhysics` driving, real Ackermann front steering, real per-wheel suspension travel, integrated wheel spin, and guardrail collision walls; added playable + 10-scenario validation runner `video/HorizonDriveShowcase60/tools/horizon_drive_v390.exe` (with `F3` debug gizmo toggle).
- **Automated Testing & Performance:** Added **`VehiclePhysicsV390Test`** (25th CTest suite). Benchmarked 12,000 fixed 120 Hz steps (100 s sim) in **`29.39 ms` (`2.45 µs / step`)** on CPU (zero per-step heap allocations). Updated `AnimationAndCameraV373Test` and `RenderingV380Test` to assert `>=` instead of exact old version/ABI constants.

## [0.38.0] — Rendering & Environment Foundations
- **GPU Instanced Rendering (`InstancedGroup`):** Added `include/horizon/Renderer/EnvironmentSystems.hpp` / `src/Renderer/EnvironmentSystems.cpp` and `World::instancedGroups` supporting per-instance transforms, per-instance RGB color tinting (`locations 3..7`, divisor `1`), visibility flags, dirty-version buffer tracking, dynamic updates, deterministic vegetation thinning (`stableDensityHash`), and shadow-pass instancing (`pbrInstancedShader` & `shadowInstancedShader`, including `alphaMode: MASK` cutout shadows).
- **Camera Frustum Culling (`Frustum`):** Implemented Gribb–Hartmann 6-plane extraction, conservative oriented-AABB transformation (Arvo method), and sphere/AABB tests integrated across ordinary objects and instanced batches in both the main pass and directional shadow pass.
- **Level of Detail (`LODGroup` / `LODLevel`):** Added real mesh-backed multi-level LOD selection with hysteresis anti-flicker, global `lodBias`, `maxRenderDistance`, optional per-level `Material` overrides (`hasMaterialOverride`) to prevent bark/branch atlas mismatches on distant simplified/billboard meshes, and procedural generators (`createGrassTuft` pointed curved blades, `createSimplifiedPineLOD` 3-tier conifer, `createCrossBillboardLOD` crossed 3-tier conifer silhouette).
- **Atmospheric Fog, Sky & Shadow Improvements:** Added `FogSettings` (`None` / `Linear` / `Exp` / `Exp2`, height falloff, and `skyHorizonBlend`) integrated into `pbrFrag` and `skyFrag`; added `enableSunDisc`, `horizonHazeHeight`, `shadowDistance`, `shadowBiasScale`, and `shadowNormalBias`; cached `lastLightSpaceMatrix` between shadow and main passes; hoisted `LODGroup tuned` out of the per-instance loop to eliminate heap copies per instance.
- **Horizon Studio Editor Integration:** Added collapsible `Culling, Instancing & LOD (v0.38)`, `Atmospheric Fog & Sky`, and `Shadows (Single-Map PCF)` sections inside the `Graphics` tab with live `RenderStats` readouts (`culledObjects`, `visibleInstances`/`totalInstances`, `culledInstances`, `instancedDrawCalls`, `lodCounts[4]`, `cpuSubmitMs`).
- **Testing & Validation:** Added **`RenderingV380Test`** (24th CTest suite) and `video/HorizonDriveShowcase60/tools/horizon_v380_validator.cpp` verifying 1920×1080 real GPU instancing + culling + LOD on Intel Arc 130T (`1,200` pines + `2,400` grass + `220` rocks: **133.0 FPS / 4.86 ms GPU / 425K tris** vs **47.1 FPS / 18.60 ms GPU / 10.72M tris** without cull/LOD; `2,500` pines = `5,120` total instances at **91.0 FPS** in `5` instanced draw calls). Updated `EnvV375Test` to assert `>= 0.37.5` instead of hardcoding `"0.37.5"`.
- **Compatibility & Honest Limitations:** Preserved `kScriptingAbiVersion = 3` and `kSceneFormatVersion = 2`. Shadow mapping remains a **single texel-snapped PCF map** (no CSM yet); `instancedGroups` are C++ runtime API (not yet serialized in `.hscene` v2); `EBO` indexed rendering is not yet implemented; `AnimationSystem.cpp` remains unwired in `Renderer`/`Editor`; `PhysicsWorld` remains linear-only (vehicle dynamics reserved for `v0.39.0`).

## [0.37.5] — HDR Environment, Integration, Regression & Showcase Readiness
- Added Radiance **`.hdr`** equirectangular decoding (`STBI_ONLY_HDR` + ACES tonemap to `RGBA8`) in `Texture.cpp` and classified `.hdr` as `AssetType::Texture` in `AssetRegistry.cpp` (keeping `.exr` explicitly marked unsupported/offline-convert).
- Added `skyboxTexture` and `skyboxIntensity` to `GraphicsSettings.hpp`; upgraded `skyFrag` to sample equirectangular sky textures via camera ray direction (`uInvViewRotProj`) and added roughness/Fresnel environment reflection sampling in `pbrFrag`.
- Fixed textured `KHR_materials_pbrSpecularGlossiness` materials treating `specularFactor=[1,1,1]` as `metallic=1.0`, eliminating mirror-like concrete walls on `little_shop.glb`.
- Added **`EnvV375Test`** (23rd CTest suite), rebuilt and round-trip verified `HorizonAssetImportTest`, ran 4-scene 1920×1080 benchmarks on Intel Arc 130T, and published full pipeline/animation/camera/audio/memory/readiness reports under `documentation/`.

## [0.37.4] — Multi-Voice Audio Engine & Memory Optimisation
- Replaced single-voice WinMM `PlaySoundA` in `AudioEngine` with a **32-voice stereo 44.1 kHz WaveOut software mixer** supporting simultaneous playback, looping, pitch resampling (`0.1×–4.0×`), pause/resume/stop, voice stealing, `tanh` soft limiting, and 3D spatial attenuation + equal-power stereo panning.
- Added built-in **Windows Media Foundation** decoding (`loadAudioFile()`) for `.mp3`, `.m4a`, `.aac`, `.wma`, and `.flac`; classified them as `AssetType::Audio` in `AssetRegistry.cpp`.
- Implemented lazy `Mesh::vertices` allocation (-27.3% CPU vertex memory), removed duplicate `wavBytes` buffers on loaded WAV/MP3 files (-50% audio clip memory), and added `TextureData::releaseCpuPixels()` after GPU upload for disk-backed textures.
- Added **`AudioAndMemoryV374Test`** (22nd CTest suite).

## [0.37.3] — Animation System, Procedural Helpers & C# Camera/Input APIs (ABI v3)
- Added modular **`AnimationSystem`** (`include/horizon/Animation/AnimationSystem.hpp`, `src/Animation/AnimationSystem.cpp`): `Quat` math, `Step`/`Linear`/`CubicSpline` Hermite interpolation, `AnimationPlayer` (loop/speed/pause/resume/seek/crossfade), `SkinData` + CPU skinning, `GltfAnimationLoader`, and frame-rate-independent `ProceduralAnimation` helpers.
- Bumped scripting ABI to **v3** across `ScriptInterop.hpp`, `ScriptEngine`, `Engine.cpp`, `EngineApi.cs`, and `ScriptHost.cs`: exposed C# `Camera` (`Position`, `Rotation`, `FieldOfView`, `LookAt`, `FollowTarget`, projection/ortho), `Input` mouse & axis APIs, `Transform.WorldPosition`, `Entity.Parent` / `FindChildByName`, and `ProceduralAnim`.
- Added **`AnimationAndCameraV373Test`** (21st CTest suite) including a synthetic animated glTF fixture and a live Roslyn-compiled C# chase-camera/wheel-spin test.

## [0.37.2] — GLB Importer & Rendering Reliability
- Fixed `GltfLoader.cpp` to decompose `node->matrix` matching `Mat4::fromTRS = T * Rz * Ry * Rx * S`, handle negative/non-uniform scales, preserve empty transform parent nodes, and isolate multi-primitive nodes under a single transform parent. All 16/16 real GLBs now match exact world vertex bounds.
- Added **`KHR_materials_pbrSpecularGlossiness`** conversion (with warnings), `alphaMode` (`OPAQUE`/`MASK`/`BLEND`), `alphaCutoff` (`discard` in both PBR and shadow map passes), `doubleSided` culling disable + normal flipping, `emissiveTexture` (unit 5), `occlusionTexture` (unit 6), and linear→sRGB `baseColorFactor` conversion.
- Added optional v2 scene serialization keys (`ALPHA_STATE`, `EXTRA_TEXTURES`) preserving full backward compatibility.
- Added **`GltfV372Test`** (20th CTest suite) verifying synthetic fixtures and all 16 real GLB models.

## [0.37.1] — Critical Reliability Hotfix, Website & Handbook Modernization

### Critical Transactional Project-Opening Fix
- Added **`ProjectManager::openProjectTransactional()`** (`include/horizon/Project/Project.hpp`, `src/Project/Project.cpp`) and **`AssetManager::swap()`** (`include/horizon/Assets/AssetManager.hpp`, `src/Assets/AssetManager.cpp`).
- Fixed **`Editor::openProjectByPath()`** (`src/Editor/Editor.cpp`) which previously continued after a startup-scene load failure, cleared `welcomeStatusMessage`, added the broken project to recent projects, hid the Welcome Screen, and returned `true`.
- Project config, assets, and startup scene are now staged into isolated instances first; on ANY failure (invalid `.hproj`, missing startup scene, corrupted startup scene), `openProjectByPath()` returns **`false`**, preserves the exact error message in `welcomeStatusMessage`, `sceneStatusMessage`, and the Load Error popup, does **not** fall back to the demo scene, does **not** overwrite the asset registry on disk, and leaves the previously open project/world/assets/history/selection **100% intact**.

### Complete Website & Official Handbook Modernization
- Updated **`website/package.json`**, **`website/index.html`** (description & `og:title`), **`website/src/data/site.ts`**, `docs.ts`, `roadmap.ts`, `features.ts`, and all pages to **`0.37.1`**, keeping historical archive entries (`v0.30.0`–`v0.37.0`) intact.
- Completely refreshed **all 8 parts** of the Official Handbook (`documentation/content/part1_intro.py`–`part8_reference.py`) against the actual `v0.37.1` source tree, including Welcome Screen, Asset Browser (`stb_image.h` + `cgltf.h`), `.hmat` Material Editor & live FBO preview, async `GL_TIME_ELAPSED` GPU Profiler, 5 Benchmark scenarios, 5 Performance Presets, atomic saves, synced material undo/redo, and v0.37.1 transactional startup-scene failure handling.

### Testing
- Added **`ProjectOpenHotfixTest`** (19th CTest suite) covering valid open, missing startup scene, corrupted startup scene, invalid `.hproj`, fresh failed open (no demo fallback), failed switch rollback preserving Project A, clean Project A → Project B switch, and `v0.37.0` project compatibility.

## [0.37.0] — Stability, Reliability & Release Quality

### Data Integrity & Project Reliability
- **Atomic Project & Layout Writes:** Converted `ProjectManager::save()` and `EditorLayoutConfig::saveToFile()` to write temporary `.tmp` files, flush/validate I/O, and swap atomically via `MoveFileExW` / `std::rename` so crashes or disk errors never corrupt existing `.hproj` or `editor_layout.ini` files.
- **Hardened Project Validation:** `ProjectManager::createProject()` now rejects empty names, invalid Windows filename characters (`/\:*?"<>|`), `.`/`..`, trailing dots/spaces, and refuses silently overwriting an existing `.hproj`. `ProjectManager::load()` validates all token extractions, rejects missing `END_PROJECT` markers and path-escaping `STARTUP_SCENE`/`SCRIPT_ASSEMBLY` paths, and clamps `WINDOW` dimensions (`320–7680 × 240–4320`).
- **Clean Project Switching:** `Editor::openProjectByPath()` now cancels active benchmarks/interactions and clears stale `AssetManager` caches, `Renderer` texture cache, `EditorHistory`, selection, rename buffers, active Material Editor state, export report, and scene list before loading a new project — preventing cross-project leakage without falling back to the demo scene on load errors.

### Material Undo/Redo Consistency
- Added lightweight **`MaterialUndoPatch`** sidecar payloads to `EditorHistory::Entry`, synchronizing **`World`**, **`AssetManager` cache**, live FBO preview, **and `.hmat` files on disk** across mixed non-material and material undo/redo sequences (1 drag = 1 undo transaction via `updateLastMaterialPatchAfter()`).

### Asset Registry Hardening
- Updated `AssetRegistry::load()` to reject empty GUIDs/paths, duplicate GUIDs, and duplicate relative paths instead of silently overwriting existing entries.

### Profiler & Automated Benchmarking QA
- Fixed initial **`Min 0.00 ms`** reading by skipping frame 0 in `Engine::run()` and rejecting sub-microsecond noise (`< 1e-6 s`) in `Profiler::recordFrame()`.
- Added **`--run-benchmarks <outDir>`** CLI runner executing all 5 real-GPU scenarios (`Empty`, `Locomotive55Mesh`, `LargeObjectCount`, `TextureHeavy`, `MaterialHeavy`) on actual hardware (`Intel(R) Arc(TM) 130T GPU`), restoring the original world afterward, and exporting verified CSV + JSON under `out/benchmarks/v0.37.0/`.

### Testing & Release Verification
- Added **`StabilityV37Test`** (18th CTest suite) covering atomic project/layout saves, spaces in paths, invalid name/traversal/overwrite rejection, malformed `.hproj` rejection, duplicate GUID/path registry rejection, profiler noise filtering, interleaved `MaterialUndoPatch` undo/redo sync, and legacy `HORIZON_SCENE 1` compatibility.
- Release & Debug MSVC `/W4`: **0 errors, 0 warnings**; **`18/18` CTest passed** in both Release (`45.41s`) and Debug (`47.32s`).

## [0.36.0] — Advanced Profiler & Performance Monitoring

### Async OpenGL 3.3 Core GPU Timing
- Added **`GpuTimerRing`** (`include/horizon/Renderer/GpuTimer.hpp`, `src/Renderer/GpuTimer.cpp`) using non-blocking 4-slot `GL_TIME_ELAPSED` query rings polled strictly via `GL_QUERY_RESULT_AVAILABLE` (never stalls the GPU with `glFinish`, never nests queries, and never substitutes CPU time for GPU time).
- Timed disjoint **Shadow Pass** and **Main Pass** inside `Renderer`, displaying honest `N/A` / `pending...` states when unavailable or unsupported.
- Live verified on **Intel(R) Arc(TM) 130T GPU (8GB)**: `GPU: 0.13–0.19 ms (Shad 0.04 ms | Main 0.09–0.15 ms)` at `115–120 FPS` (120 Hz VSync).

### Upgraded Profiler & Memory Reporting
- Expanded **`Profiler`** (`include/horizon/Core/Profiler.hpp`, `src/Core/Profiler.cpp`) with pre-reserved zero-allocation history buffers (`60`, `180`, or `360` frames) for **FPS**, **CPU Frame (ms)**, **GPU Render (ms)**, and **Process Working Set (MB)**.
- Added exact OS working set sampling via Win32 `GetProcessMemoryInfo` (`psapi`) alongside clearly labeled **Estimated GPU Texture / Mesh MB** (computed from `GpuTexture::getWidth()/getHeight()` RGBA8+mip estimate and vertex buffer bytes).
- Upgraded the **Profiler** bottom-drawer tab with a 2×2 Antique Brass graph layout, CPU subsystem breakdown (`Render`, `UI`, `Physics`), GPU adapter string, configurable history buttons (`60 | 180 | 360`), and `Reset Stats`.

### Evidence-Driven Renderer Optimizations
- Added per-frame GL state caching across `GL_TEXTURE0..4` (`lastBoundTex[5]`) and `lastBoundVao` in `Renderer.cpp`, skipping redundant binds and reporting exact `redundantTexBindsSkipped` / `redundantVaoBindsSkipped` counts (e.g. `8 tex` skipped on a 4-draw showcase scene).

### Repeatable Benchmark Mode & CSV/JSON Export
- Added **`BenchmarkSession`** (`include/horizon/Core/Benchmark.hpp`, `src/Core/Benchmark.cpp`) with 5 reproducible scenarios (`Empty`, `Locomotive55Mesh`, `LargeObjectCount`, `TextureHeavy`, `MaterialHeavy`), warm-up vs measurement frame separation, startup spike tracking, VSync-limited detection, safe scene save/restore, and **CSV / JSON export** (`out/benchmarks/`).

### Five Performance Presets & Persistence
- Expanded `QualityPreset` (`include/horizon/Renderer/GraphicsSettings.hpp`) to **`Very Low`**, **`Low`**, **`Medium`**, **`High`**, and **`Custom`** with clamped `renderScale` (`0.5×–1.0×`) applied to the offscreen viewport FBO (leaving ImGui crisp at native resolution).
- Persisted `preferredQualityPreset`, custom overrides, and `profilerHistoryLength` in `EditorPreferences` (`HORIZON_PREFS 1`).

### Testing
- Added **`ProfilerAdvancedTest`** (17th CTest suite) covering fixed history rings (`60/180/360`), Win32 exact working set, GPU timer unsupported/pending fallback integrity, benchmark warm-up separation/startup spike/VSync detection/CSV & JSON export, all 5 presets, and preferences persistence.

## [0.35.0] — Professional Material Editor

### Reusable `.hmat` Material Asset System
- Added versioned project-local **`HORIZON_MATERIAL 1`** asset format (`include/horizon/Scene/MaterialAsset.hpp`, `src/Scene/MaterialAsset.cpp`) with atomic save/load, stable GUID (`ID`), `NAME`, PBR surface parameters (`BASE_COLOR`, `METALLIC`, `ROUGHNESS`, `AO`, `ALPHA`, `TRANSPARENT`, `UNLIT`, `USE_PBR`), emission (`EMISSION_ENABLED`, `EMISSION`), 4 portable project-relative texture slots (`ALBEDO_MAP`, `NORMAL_MAP`, `METALLIC_MAP`, `ROUGHNESS_MAP`), `UV_SCALE`/`UV_OFFSET`, `FILTER`/`WRAP`, range/finite sanitization, version & `END_MATERIAL` validation, and forward-compatible unknown-field skipping.
- Added `AssetType::Material` (`.hmat`) to `AssetRegistry` and full CRUD + caching (`loadMaterialAsset`, `saveMaterialAsset`, `createMaterialAsset`, `duplicateMaterialAsset`, `listMaterialPaths`, `applyMaterialToWorld`) in `AssetManager`.
- Extended `Material` with `emissionEnabled`, `materialAssetPath`, `materialId`, `uvScaleX/Y`, `uvOffsetX/Y`, and added `uUVScale`/`uUVOffset` shader support plus `Shader::setVec2()`.

### Dedicated Material Editor & Real OpenGL 3.3 FBO Preview
- Added **`Renderer::renderMaterialPreview()`** rendering into an isolated `256×256` OpenGL 3.3 Core `Framebuffer` using the real `pbrShader`, texture cache, hemisphere environment lighting, and key/fill lights across **Sphere**, **Cube**, and **Plane** meshes (zero fake static images).
- Added **`Materials` bottom-drawer tab** with `.hmat` list (`New`, `Dup`, `Ren`, `Del` confirm modal, `Convert Selected -> .hmat`), interactive drag-to-orbit preview with shared reference counter & `Apply to Selected`, Surface/Emission/Texture Slot editor with live thumbnails and missing-file warnings, `Save .hmat`, and `Reset`.
- Integrated Inspector (`Material Asset` status/missing warning, `Edit in Material Editor`, `Convert to .hmat...`, `Detach (Make Local)`) and Asset Browser (`[MAT]` badge, `Materials` filter, double-click/open/apply).
- Integrated `EditorHistory` transaction undo/redo (1 undo entry per slider drag; live world propagation via `applyMaterialToWorld()`; disk write deferred until release).
- Extended `EditorLayoutConfig::sanitize()` bottom tab clamp from `0..5` to `0..6`.

### Scene Serialization & Relocation Portability
- Updated `SceneSerializer` (`HORIZON_SCENE 2`) to emit `MAT_REF`, `EMISSION_ENABLED`, and `UV_TRANSFORM` while preserving inline `PBR`/`TEXTURES` fallback values and logging an honest warning if a `.hmat` file is missing during load.

### Testing
- Added **`MaterialAssetTest`** (16th CTest suite) covering creation, serialization/deserialization, version rejection, invalid/truncated rejection, forward-compatibility, missing texture handling, duplication with fresh GUID, shared live propagation, sibling GLB sub-mesh isolation, undo/redo, full project relocation portability, and missing `.hmat` inline fallback.

## [0.34.2] — Embedded GLB Texture Pipeline Fix

### Embedded GLB / glTF Texture Importing & Material Assignment
- Added **`TextureLoader::loadFromMemory()`** supporting embedded PNG, JPEG, BMP, TGA, and PPM images with MIME-type parsing, magic-byte sniffing when MIME types are omitted, `kMaxTextureDim = 8192` / `kMaxDecodedBytes = 128 MB` limits, and explicit error messages on unsupported MIME types (e.g. `image/webp`) or corrupt buffers.
- Upgraded **`GltfLoader`** to extract & decode all embedded GLB `bufferView` images and `data:` base64 URIs once by glTF image index, resolve external relative texture URIs, extract **`normalTexture`** and **`metallicRoughnessTexture`** alongside **`baseColorTexture`** / **`baseColorFactor`**, honor `TEXCOORD_0` / `TEXCOORD_1`, and emit deterministic `#node:<idx>` sub-mesh keys.
- Upgraded **`AssetManager::loadGltfScene()`** and **`loadModel()`** to:
  - Write extracted embedded PNG/JPEG images portably to `assets/imported/<stem>_img<idx>.<ext>` (registered in `AssetRegistry`) when a project root is set, or under `embedded:<model>#img:<idx>` standalone.
  - Split glTF `metallicRoughnessTexture` channels (`G` → roughness, `B` → metallic) to match Horizon's PBR shader samplers.
  - Cache and resolve `#node:<idx>` sub-meshes so reloading a 55-mesh GLB scene parses the file once without duplicating geometry.
- Updated **`SceneSerializer`** to preserve `#node:<idx>` sub-mesh suffixes across save and reload.
- Updated **`Editor::spawnAssetIntoScene()`** to assign `albedoMap`, `normalMap`, `metallicMap`, and `roughnessMap` across every imported child mesh (preserving `baseColorFactor`, `alpha`, `metallic`, `roughness`) and log honest warnings if any texture fails to decode.
- Added one-shot missing-texture warnings in **`Renderer::resolveTextureId()`** so missing textures are never silently replaced with white.

### Testing
- Expanded **`AssetPipelineTest`** with two independent embedded-texture GLBs (GLB #1 embedded PNG with omitted MIME sniffing, GLB #2 multi-material embedded PNG + JPEG with `#node:0`/`#node:1` save → close → reopen verification) plus GLB #3 unsupported `image/webp` MIME warning verification.

## [0.34.1] — Performance Fix & Horizon Studio Welcome Screen

### Performance Fixes
- Eliminated per-frame filesystem polling in `Editor::renderAssetsTab()` and `Editor::renderAssetBrowserPreview()` by adding **`rebuildAssetBrowserCache()`** (`cachedFolders`, `cachedItems`, `cachedMissingCount`, `cachedDupGroupCount`, `cachedSelectedModified`, `cachedSelectedMissingDeps`). On a 2,000-file `assets/` stress test, idle CPU dropped **61.3%** (`1.938s` → `0.750s` over 3s, **2.58× faster**).
- Replaced per-frame `"uPointLights[" + std::to_string(i) + "]..."` heap allocations in `Renderer.cpp` with static precomputed uniform name arrays.
- Skipped 3D shadow + PBR FBO passes while the Welcome Screen is visible for instant, quiet startup.

### Horizon Studio Welcome Screen
- Added **`EditorPreferences`** (`include/horizon/Editor/EditorPreferences.hpp`, `src/Editor/EditorPreferences.cpp`, `HORIZON_PREFS 1`) stored in `%LOCALAPPDATA%\HorizonEngine\preferences.ini` with atomic save/load, corruption recovery, dynamic default project storage directory (`%USERPROFILE%\Documents\Horizon Projects`), `showWelcomeOnStartup`, and deduplicated recent projects history (capped at 10) with missing-project detection.
- Added full **Horizon Studio Welcome Screen** (`Get Started`, `Recent Projects`, `Project Storage` with `Open Folder` & `Change Location...`, `What's New`, verified `Documentation` links, `Show Welcome Screen on Startup` checkbox, and `Horizon Interactive` footer).
- Added **`File → Welcome Screen`** and **`File → Open Project...`** (native Windows `GetOpenFileNameW` `.hproj` picker with inline path fallback).
- Extended **`EditorRefinementTest`** to verify `EditorPreferences` persistence, spaces in paths, deduplication, cap enforcement, removal, and corrupt-file fallback.

## [0.34.0] — Complete Asset Pipeline

### New Formats & Lightweight MIT Dependencies
- Added **PNG & JPEG** texture decoding via vendored single-header **`external/stb/stb_image.h`** (MIT OR Unlicense, Sean Barrett) with pre-decode `stbi_info_from_memory` bounds checks against `kMaxTextureDim = 8192` and `kMaxDecodedBytes = 128 MB`, preserving existing hardened BMP, TGA, and PPM decoders.
- Added **glTF 2.0 & GLB** model importing via vendored single-header **`external/cgltf/cgltf.h`** (MIT License, Johannes Kuhlmann) and **`GltfLoader`** (`include/horizon/Assets/GltfLoader.hpp`, `src/Assets/GltfLoader.cpp`), preserving vertex positions, normals, UVs, PBR metallic-roughness material factors, external `.bin`/texture dependency lists, quaternion-to-Euler node rotation, and two-pass parent-child hierarchy resolution.

### Upgraded Asset Registry v2 & Portability
- Upgraded `AssetRegistry` to **`HORIZON_ASSET_REGISTRY 2`** (fully backwards compatible with v1) adding per-asset `importSettings`, `dependencies`, `moveOrRenameAsset()` preserving **exact stable GUIDs**, `removeByGuid()`, `findDuplicatesByHash()`, and `validateDependencies()`.
- Added `AssetManager::loadModel()`, `loadGltfScene()`, `renameOrMoveAsset()`, and `deleteAsset()` keeping mesh/texture caches and `keyByGuid` synchronized across rename/move operations.
- Updated `SceneSerializer` and `Editor::handleDroppedFiles` to load `.gltf`/`.glb` and `.png`/`.jpg`/`.jpeg` via project-relative paths.
- Updated `ProjectConfig::engineVersion` default to `kVersionString`.

### Dedicated Asset Browser, Interactive Previews & Viewport Drag-and-Drop
- Replaced the basic Assets drawer with a 3-pane **Asset Browser**: left folder tree (with `+ Create Folder`), center **Grid / List view** (persisted in `editor_layout.ini` via `assetGridView`/`assetSortMode`) with search, type filter, sorting, right-click context menus, duplicate/missing badges, and drag-and-drop sources (`HORIZON_ASSET_PATH`).
- Added real **OpenGL texture thumbnails** on Grid cards and Preview pane via `Renderer::getPreviewTextureId()` reusing the generation-aware `textureCache`.
- Added an **interactive 3D wireframe orbit preview** for `.obj`/`.gltf`/`.glb` models in the Preview pane (drag to orbit, scroll to zoom, Reset View, vertex/triangle/dependency counts), plus audio preview playback, rename modal (GUID-preserving), delete confirmation modal, and direct **Scene Viewport drag-and-drop** spawning (preserving multi-mesh glTF hierarchies) with full undo/redo and dirty-state tracking.

### Testing
- Expanded **`AssetPipelineTest`** to verify PNG & JPEG decoding/rejection, glTF 2.0 & GLB loading, missing `.bin` detection, child-before-parent glTF hierarchy resolution, duplicate content-hash detection, rename/move GUID stability, Registry v2 save/load + v1 backward compatibility, and a **full project relocation portability test** (copying an entire project to a new directory, deleting the original, and reopening with 0 missing assets).

## [0.33.0] — Editor Refinement

### Resizable Workspace & Versioned Layout Persistence
- Added interactive vertical and horizontal **resizable splitters** separating Hierarchy, Scene Viewport, Inspector, and Bottom Drawer with antique-brass hover/active highlights and minimum panel/viewport guarantees (`Editor::renderSplitterVertical`, `renderSplitterHorizontal`).
- Extracted versioned **`EditorLayoutConfig`** (`include/horizon/Editor/EditorLayout.hpp`, `src/Editor/EditorLayout.cpp`, `HORIZON_LAYOUT 1`) with full backwards compatibility for unversioned `v0.32.0` `editor_layout.ini`, safe clamping/NaN/corruption recovery, `clampToWindow()`, and `View -> Reset Workspace Layout`.

### Improved Tree Hierarchy & Scene Graph Safety
- Added `World::isDescendantOf`, `World::canReparent`, `World::reparentObject`, `World::getRootObjects`, and `World::getChildren` preventing self-parenting, dead-parent references, and circular hierarchy cycles.
- Upgraded Hierarchy to **recursive expandable/collapsible tree nodes** (`ImGui::TreeNodeEx`) with indentation, **drag-and-drop parenting** onto entities or the **Scene Root** drop bar, inline **`F2` rename**, **`Shift+Click` range selection**, `Create Empty Child`, `Unparent to Root`, and parent breadcrumbs while searching.

### Inspector & Keyboard Shortcuts
- Upgraded Inspector with **Parent readout + Unparent button**, true **multi-object mixed-value indicators** and delta editing for Transform (`Position`, `Rotation`, `Scale`) and PBR Material (`Color`, `Unlit`, `Metallic`, `Roughness`) committing one undo transaction per drag, plus explicit **Reset / Remove** controls across Mesh, Material, Light, Physics, and Audio Source.
- Added guarded keyboard shortcuts (respecting `WantCaptureKeyboard`/`WantTextInput` and legacy `Tab` free-fly capture): `Q/W/E/R` (Select/Move/Rotate/Scale), `F2` (Rename), `Ctrl+F` (Search Hierarchy), and `Ctrl+1/2/3` (Toggle Hierarchy/Inspector/Bottom Drawer).

### Testing
- Added **`EditorRefinementTest`** (15th automated CTest suite) covering parent-child operations, cycle prevention, undo/redo reparent & rename, versioned/legacy/corrupt layout configs, minimum viewport clamping, and scene serialization hierarchy round-trip.
- Updated `ProjectAndSystemsTest` to verify `kVersionString` dynamically.

## [0.32.0] — Complete Viewport Interaction System

### Viewport Camera Controls
- Added pivot-based editor camera orbit (`Camera::orbit`, RMB + drag only — hover never rotates camera), view-plane pan (`Camera::pan`, MMB + drag scaled by distance), smooth exponential zoom (`Camera::zoomToPivot`, scroll wheel), `focusOnBounds()` (`F` key, with scene-focus fallback), and `resetSceneView()` (`Home` key).
- Added configurable zoom limits (`minZoomDistance`/`maxZoomDistance`) and orbit/pan/zoom sensitivities while preserving the full existing `Camera` API and pitch clamping (`[-89°, +89°]`).

### Object Selection & Ray Picking
- Added `ViewportInteraction` (`include/horizon/Editor/ViewportInteraction.hpp`, `src/Editor/ViewportInteraction.cpp`) with exact Gauss-Jordan 4×4 matrix inversion, NDC ray unprojection supporting Perspective and Orthographic projections, transformed-AABB broadphase, and exact double-sided Möller–Trumbore ray-vs-triangle picking against real scene mesh geometry (plus selectable proxy spheres for enabled meshless lights).
- Integrated left-click selection, empty-space deselection, `Ctrl+Click` multi-selection toggle, selection synchronization with Hierarchy & Inspector, and automatic dead-entity selection pruning.

### Transform Gizmo System & Renderer Overhaul
- Upgraded `Renderer::renderGizmoOverlay` with dynamic VBO resizing, multi-selection antique brass highlight boxes, camera-distance-adaptive gizmo scaling, hover/active axis highlight feedback, and depth-disabled overlay rendering.
- **Move tool:** X (red), Y (green), Z (blue) shafts with 4-fin arrowhead cones and axis-constrained translation.
- **Rotate tool:** Full 48-segment X/Y/Z 3D rotation rings with ring-tangent drag math and Local/Global orientation.
- **Scale tool:** X/Y/Z shafts with 3D end-cube handles plus Antique Brass center Uniform scale cube handle (and `Shift` uniform scale), clamped safely above `0.05`.

### Interaction Priority, Snapping & Undo/Redo
- Implemented strict `ViewportInteractionMode` priority state machine (`GizmoDrag` > `CameraOrbit`/`CameraPan` > `ObjectPick` > Editor UI), respecting `ImGui::GetIO().WantCaptureKeyboard || WantTextInput` and releasing drags cleanly even if the cursor leaves the viewport.
- Added `Escape` cancellation restoring pre-drag transforms across all selected objects and discarding the active `EditorHistory` transaction.
- Added multi-object gizmo drag support committing **one** undo transaction per completed drag.
- Upgraded viewport toolbar with `Select`, `Move`, `Rotate`, `Scale`, `Global`/`Local`, `Snap`, `SnapCfg` popup (`0.5` units, `15°`, `0.1` scale — persisted in `editor_layout.ini`), `Focus`, and `Reset`.

### Testing
- Added `ViewportInteractionTest` (14th automated CTest suite) covering camera orbit/pan/zoom/pitch/focus/resize, offset-viewport ray generation, nearest-hit/hidden/destroyed picking, Move/Rotate/Scale gizmo hit-testing, Local vs Global basis, snapping, cancel transactions, and state-machine priority.

## [0.31.0] — Stabilisation, Reliability & Engineering Improvement Release

### Editor Stability & Undo/Redo
- Added `EditorHistory` multi-frame edit transaction API (`beginTransaction`, `commitTransaction`, `cancelTransaction`) with labels and snapshot limits (`src/Editor/EditorHistory.cpp`).
- Fixed transform Inspector undo bug so `DragFloat3` captures the true pre-edit state before mutation and commits a single undo entry per drag.
- Extended pre-edit undo and dirty-state tracking across Name, Tag, Visibility, Transform, Mesh, PBR Material, Light, Physics, Audio, and C# Script components/fields.
- Added Unsaved Changes modal (`Save & Continue` / `Don't Save` / `Cancel`) protecting New Scene, Load Scene, Load Demo, New Project, and Exit actions.
- Added Load Error popup (no silent fallback to demo scene on failed `--game`/`--scene` loads).
- Guarded editor keyboard shortcuts with `ImGui::GetIO().WantCaptureKeyboard || WantTextInput`.
- Implemented interactive mouse-driven 3D Move/Rotate/Scale gizmos in the viewport (`handleViewportGizmoDrag`) with screen-space axis hit-testing, Local/Global support, snapping, Shift uniform scale, and undo transactions.
- Added multi-object mixed-value notice and bulk Show/Hide All controls in the Inspector.

### Engine Initialization & Entity Lifetime
- Added explicit `EngineInitStage` tracking with strict reverse-order rollback during `Engine::shutdown()` on partial initialization failure.
- Added `destroyedIds` tombstone tracking, `isEntityAlive(id)`, `wasEntityDestroyed(id)`, `getRevision()`, and `markModified()` on `World` to prevent destroyed entity ID aliasing and invalid managed callbacks.

### Project Asset Pipeline & Portability
- Added `PathResolver` (Windows slash normalization, project-root containment / traversal rejection, safe legacy absolute-to-relative migration) and `AssetRegistry` (`asset_registry.hreg`, stable FNV-1a GUIDs, content hashes, atomic save/load, `scanDirectory`, change detection, missing-asset tracking).
- Integrated `AssetRegistry` into `AssetManager` using canonical relative-path keys so duplicate filenames in different folders (e.g. `assets/terrain/stone.bmp` vs `assets/buildings/stone.tga`) remain distinct.
- Added `importProjectAssets`, `reimportAsset`, `reimportAllChanged`, `removeTexture`, missing-asset diagnostics, and generation-based GPU texture cache invalidation (`Renderer::invalidateTexture` / `clearTextureCache`).
- Updated `ProjectManager` with `ASSET_REGISTRY` support and automatic registry initialization/scanning on project creation and open.
- Updated `SceneSerializer` with optional `projectRoot` and `AssetManager*` for portable relative OBJ paths, safe legacy absolute migration, and non-crashing missing-asset logging.

### C# Scripting Stability (ABI v2 preserved)
- Added compile-time `static_assert` layout verification on `ScriptInterop.hpp` C-ABI structs (`ScriptVec3`, `ScriptFieldInfo`).
- Replaced scattered static callback pointers in `ScriptEngine` with explicit `ScriptCallbackContext` and added `isEntityAlive(id)` guards on entity callbacks.
- Updated `ScriptHost.cs` `LoadScriptAssembly` to validate candidate collectible `AssemblyLoadContext` before unloading the previous ALC, preserving working scripts on failed reload.
- Added idempotent `SafeDestroyBehaviour` / `Destroyed` flag to prevent repeated `OnDestroy` calls and pinned `activeBridge` against GC collection.
- Improved `ScriptCompiler` discovery priority: explicit user path → `HORIZON_CSC`/`CSC` env vars → Visual Studio Roslyn `csc.exe` → `dotnet/sdk` `csc.dll`.

### Physics Improvements
- Replaced unrestricted all-pairs simulation checks with a lightweight uniform spatial-hash grid broadphase (`setBroadphaseCellSize`, sorted packed pair deduplication, `largeBodies` fallback >64 cells).
- Added `PhysicsStats` instrumentation (`totalBodies`, `broadphaseCandidatePairs`, `allPairsBaseline`, `narrowphaseTests`, `collisionsDetected`, `stepTimeMs`) surfaced in the Profiler tab.
- Implemented exact shape-specific `overlapSphere()` (Sphere, Capsule, Box), improved Capsule-vs-Box closest-point collision, and exact `intersectRayCapsule()` (shaft + hemispheres).
- Explicitly documented that rotated oriented boxes (OBB) are not implemented (`Box` remains axis-aligned AABB).

### Rendering & Decoder Hardening
- Hardened `TextureLoader` against malformed files: `kMaxTextureDim = 8192`, `kMaxDecodedBytes = 128 MB`, integer overflow checks, BMP `dibSize`/`pixelOffset`/`BI_BITFIELDS`/`INT32_MIN` guards, TGA horizontal-origin (`desc & 0x10`) fix, strict TGA RLE incomplete/bounds checks, and PPM payload overflow checks.
- Hardened `Framebuffer` creation, resizing, invalid dimensions, `glGenFramebuffers == 0`, incomplete status logging, and null-FBO bind guard.
- Improved directional shadow camera to focus on the camera forward view with texel snapping to reduce shimmering.
- Added `droppedPointLights` warning counter (max 8 active point lights) surfaced in the Profiler tab.
- Honestly renamed the single-pass bright-threshold lift to **Soft Glow** (not full multi-pass HDR separable Gaussian blur bloom).

### Build, Export & Testing
- Hardened `BuildPipeline` with profile-aware executable resolution (`Development` → `build/development/Horizon.exe`, `Release` → `build/release/Horizon.exe`), hard error on missing required script DLL, atomic staging directory export, post-copy verification, rich `export_manifest.txt`, quoted `RunGame.bat` supporting spaces, and `asset_registry.hreg` validation/copying.
- Guarded `ScriptingTest` in `CMakeLists.txt` behind `ROSLYN_CSC AND DOTNET_SHARED_DIRS` so missing .NET prerequisites skip honestly rather than failing/misreporting.
- Added `EditorStabilityTest` and `AssetPipelineTest`, and expanded `PhysicsTest`, `ScriptingTest`, and `ProjectAndSystemsTest` (13 automated CTest suites when .NET prerequisites are present).

## [0.30.0] — Game Development Platform, Cleanup & Modernization

- Added `ProjectManager` (`.hproj` creation from `Empty3D` and `SkyCollectorCS` templates, save/load, asset scanning).
- Added `BuildPipeline` (project validation, dependency detection, `Development`/`Release` export profiles, standalone game export with `RunGame.bat` and `export_manifest.txt`).
- Added standalone runtime CLI flags (`--game <project.hproj>`, `--scene <file.hscene>`, `--version`).
- Upgraded `examples/SkyCollectorCS/` into a complete `.hproj` reference project.
- Standardized repository build/distribution layout (`build/development/`, `build/release/`, `dist/HorizonEngine-v0.30.0/`).
- Archived legacy root artifacts (`Horizon_v0.14.exe`, `HorizonEngine_0.13_Editor_Patch.zip`) into `archive/legacy/` and removed stale `main.obj`.
- Modernized documentation (`BUILDING.md`, `docs/EDITOR_GUIDE.md`, `docs/RENDERING_AND_PHYSICS.md`, `docs/PROJECTS_AND_EXPORT.md`, `docs/SCRIPTING_SDK.md`, `README.md`).
- Added `ProjectAndSystemsTest` (11th automated CTest suite).

## [0.29.0] — C# Scripting Evolution (ABI v2)

- Upgraded C-ABI interop contract to `kScriptingAbiVersion = 2`.
- Exposed `Material.Metallic`, `Material.Roughness`, `Physics.Raycast`, and `Audio.Play(clip, vol, AudioChannel)` to C# scripts.
- Upgraded `ScriptCompiler` with `.NET SDK` detection + install guidance, structured Roslyn diagnostic parsing (`ScriptDiagnostic`), portable PDB generation (`/debug:portable`), 4 script templates, and `.csproj` generation for external IDEs.

## [0.28.0] — Physics & Gameplay Expansion

- Extended `PhysicsBody` and `PhysicsWorld` with `Sphere` and `Capsule` colliders (preserving `Box`/AABB), 32-bit collision layers & masks, `isCharacterController` flag, and `overlapSphere()`.
- Added `InputMap` named input action mapping and axis evaluation.
- Added `Prefab` (`.hprefab`) save and spawn utilities preserving PBR materials, textures, physics, audio, and C# scripts.
- Upgraded `AudioEngine` with independent `SFX`, `Music`, and `UI` audio channels.

## [0.27.0] — Advanced OpenGL 3.3 Core Rendering

- Added zero-dependency `TextureLoader` (`.bmp`, `.tga`, `.ppm`) and `GpuTexture` plus built-in procedural textures (`white`, `checker`, `grid`, `metal_brushed`, `stone`, `flat_normal`).
- Added `Framebuffer` for offscreen viewport rendering and directional depth-only shadow maps.
- Extended `Material` with PBR parameters (`metallic`, `roughness`, `ao`, `emissiveColor`, `emissiveIntensity`, `alpha`, `transparent`, albedo/normal/metallic/roughness map names).
- Upgraded `Renderer` to Cook-Torrance GGX PBR shader with screen-space normal mapping, PCF 3×3 directional shadow mapping, procedural gradient skybox, ACES filmic tone mapping, optional bright-pass bloom, back-to-front sorted transparency, and Orthographic camera support.
- Updated `GraphicsSettings` presets (`Low`, `Medium`, `High`) to preserve integrated GPU performance.

## [0.26.0] — Horizon Studio Editor Overhaul

- Introduced official Horizon Engine visual identity (`EditorTheme`): **Graphite**, **Dark Charcoal**, **Antique Brass**, and **Warm Silver**.
- Replaced floating panels with a structured split-pane IDE shell: main menu bar, toolbar, left Hierarchy sidebar, central offscreen FBO Viewport (`Scene View` / `Game View`, `Persp` / `Ortho`, antique brass selection box & gizmo axes), right Inspector sidebar, bottom tabbed drawer (`Assets`, `Console`, `Profiler`, `C# Scripting`, `Build & Export`, `Graphics & Lighting`), and bottom status bar.
- Added persistent workspace layout (`editor_layout.ini`), multi-object selection (`Ctrl+Click`), Hierarchy context menus, grid/angle snapping, Local/Global gizmo toggle, drag-and-drop asset importing, New Project dialog, and About Horizon Engine dialog.

## [0.25.0] — Standalone C# Packaging, SDK & Complete C# Example Game

- Added `examples/SkyCollectorCS/` complete C# game (`GameManager.cs`, `PlayerController.cs`, `CoinSpinner.cs`, `HazardPatrol.cs`, `sky_collector_cs.hscene`).
- Added automated CMake builds via Roslyn `csc.exe` producing `managed/Horizon.Core.dll`, `managed/Horizon.Runtime.dll`, `managed/Horizon.runtimeconfig.json`, and `scripts/SkyCollectorCS.Scripts.dll`.
- Added `scripts/package_game.ps1` standalone packaging helper.
- Added complete SDK documentation in [docs/SCRIPTING_SDK.md](docs/SCRIPTING_SDK.md).
- Added end-to-end automated `ScriptingTest` executing real .NET CoreCLR hosting, Roslyn compilation, lifecycle callbacks, `[SerializeField]` overrides, `GetComponent<T>()`, exception safety, collectible ALC hot-reload, and `SkyCollectorCS` gameplay.

## [0.24.0] — Inspector Script Properties, Hot-Reload & Scene Serialization

- Integrated live C# script attachment, enable/disable toggles, removal, and editable `[SerializeField]` properties (`float`, `int`, `bool`, `string`, `Vec3`) into the Editor Inspector.
- Added Editor **C# Scripting** panel (`View -> C# Scripting`) with .NET runtime status, exception counter, assembly loader, hot-reload button, and script template creator.
- Added collectible `AssemblyLoadContext` hot-reload preserving serialized field values without locking DLL files on disk.
- Extended `HORIZON_SCENE 2` serialization with optional `SCRIPT` and `SCRIPT_FIELD` entries while retaining full backwards compatibility with `HORIZON_SCENE 1` and earlier v2 scenes.

## [0.23.0] — C# Lifecycle Callbacks, Engine APIs & Exception Safety

- Implemented `Awake()`, `Start()`, `Update(float)`, `FixedUpdate(float)`, `OnCollisionEnter(Entity)`, `OnTriggerEnter(Entity)`, and `OnDestroy()` dispatch.
- Exposed `Transform`, `Material`, `PhysicsBody`, `Input`, `Time`, `Debug`, `Audio`, and `Scene` C# APIs via the stable C-ABI interop table.
- Supported multiple scripts per `GameObject` and cross-component communication (`GetComponent<T>()`, `GetComponents<T>()`).
- Wrapped every managed lifecycle invocation in exception handlers forwarding diagnostics to native `Logger` without crashing C++.

## [0.22.0] — Horizon.Core C# SDK & Script Compiler

- Added `managed/Horizon.Core/` pure safe C# SDK (`Vec3`, `KeyCode`, `SerializeFieldAttribute`, `Entity`, `GameBehaviour`, `EngineBridge`, components, and static APIs).
- Added `ScriptCompiler` wrapping Roslyn `csc.exe` with response-file compilation and C# script template generation.
- Added `ScriptComponent` attachment support on `GameObject` with safe cloning/duplication in `World`.

## [0.21.0] — .NET CoreCLR Runtime Hosting & C-ABI Interop

- Added `include/horizon/Scripting/ScriptInterop.hpp` defining the stable C-ABI contract (`kScriptingAbiVersion = 1`) using `uint64_t` entity IDs.
- Added `DotNetHost` dynamically loading .NET 8+ `hostfxr.dll` / `libhostfxr.so` and binding `[UnmanagedCallersOnly]` entry points in `Horizon.Runtime.dll`.
- Added `managed/Horizon.Runtime/ScriptHost.cs` and `managed/Horizon.runtimeconfig.json`.
- Added `ScriptEngine` managing runtime lifecycle, context binding, and safe script execution.

## [0.20.0] — First Playable Game & Release Polish

- Added `PlayableGame` ("Horizon Sky Collector") — a playable 3D arcade demo built directly on Horizon Engine's `World`, `AssetManager`, `PhysicsWorld`, `AudioEngine`, `Camera`, `Renderer`, and `Editor`.
- Added seamless Editor Mode ↔ Play Mode toggling (`F5` or menu/button) with automatic `World` and `Camera` snapshot backup and restore.
- Added Play Mode HUD with score, coins collected, lives, elapsed timer, best time, Pause (`P`), Restart (`R`), Victory, and Game Over screens.
- Added third-person smooth follow camera, patrolling hazards, rotating collectible pyramids, elevated jump platforms, corner beacon point lights, and sound effects.
- Added `examples/FirstPlayable/sky_collector.hscene` (HORIZON_SCENE v2) and guide.
- Added `Core/Version.hpp` as the single source of truth for engine and scene format versions.
- Added automated `WorldAndGameTest` covering hierarchy, duplication, undo/redo, and the full playable game loop.

## [0.19.0] — Audio System

- Added `AudioEngine` with zero external dependencies (uses Windows WinMM `PlaySoundA` for async playback and supports a headless mode for automated testing and non-Windows platforms).
- Added RIFF/WAVE PCM loader supporting 8-bit and 16-bit mono/stereo WAV files from disk or memory with strict header validation.
- Added procedural WAV sound synthesis (`click`, `jump`, `coin`, `hit`, `win`, `lose`) with smooth attack/decay envelopes.
- Added `AudioSource` component on `GameObject` (serialized in `HORIZON_SCENE 2`).
- Added Editor Audio panel with master volume, mute toggle, WAV loading, and clip preview.
- Added automated `AudioTest` regression tests.

## [0.18.0] — Physics Foundation

- Added `PhysicsBody` component (`Static`, `Dynamic`, `Kinematic`, mass, gravity scale, restitution, friction, velocity, half-extents, auto-bounds, grounded flag, trigger volumes).
- Added `PhysicsWorld` with fixed-timestep accumulation, gravity integration, narrowphase AABB-AABB collision detection and MTV impulse resolution, surface friction, and trigger overlap events.
- Added `PhysicsWorld::raycast()` against world-space object AABBs.
- Added Physics Body editor section in the Inspector and physics timing readout in the Profiler.
- Added automated `PhysicsTest` regression tests.

## [0.17.0] — Lighting & Graphics Settings

- Added `Light` component supporting `Directional` and `Point` lights (`color`, `intensity`, `range`, `direction`).
- Extended `Material` with `ambientStrength`, `diffuseStrength`, `specularStrength`, `shininess`, and `unlit` flag.
- Upgraded `Renderer` to an OpenGL 3.3 Core Blinn-Phong shader supporting hemisphere-tinted ambient, 1 directional light, up to 8 attenuated point lights, unlit fast path for integrated GPUs, and soft tonemapping.
- Added interleaved vertex buffers (`position`, `normal`, `uv`) and inverse-transpose 3x3 normal matrices.
- Added optional ground reference grid and RGB origin axes renderer.
- Added `GraphicsSettings` with `Low`, `Medium`, and `High` quality presets, lighting toggle, backface culling toggle, wireframe mode, VSync toggle, clear color, and max point light limit.
- Added `Window::setVSync()`, `Window::setTitle()`, and `Shader` uniform location caching (`setBool`, `setMat3`).
- Added Editor Lighting & Graphics panel.

## [0.16.0] — Expanded Scene Editor Workflows

- Added `EditorHistory` bounded snapshot undo/redo stack (`Ctrl+Z` / `Ctrl+Y`).
- Added `GameObject` renaming, tags, visibility toggles, and parent-child hierarchy with cycle-safe world transform resolution and safe child unparenting on delete.
- Added `World::findObjectById`, `findObjectByName`, `duplicateObject`, `generateUniqueName`, and `cloneInto`.
- Upgraded `SceneSerializer` to `HORIZON_SCENE 2` (saving ambient lighting, tags, visibility, parenting, materials, primitives, custom OBJ references, lights, physics bodies, and audio sources) while preserving full backwards compatibility with `HORIZON_SCENE 1`.
- Added `SceneStorage::deleteScene` with strict path-traversal protection.
- Upgraded Editor with top menu bar, keyboard shortcuts (`Ctrl+S`, `Ctrl+Z`, `Ctrl+Y`, `Ctrl+D`, `Delete`, `F5`), hierarchy search filter, visibility checkboxes, object badges, parent selector, mesh switcher, and live `Console` log panel (`Core/Logger`).
- Added `Camera::setPosition`, `setYawPitch`, `setZoom`, `lookAt`, `Up`/`Down` movement (`E`/`Q`).

## [0.15.0] — Asset Management & Model Importing

- Added `Core/Math.hpp` lightweight C++20 math library (`Vec3`, `Mat4`, `AABB`, `Ray`, normal matrix, radians/degrees helpers).
- Extended `Mesh` with interleaved `Vertex` data (position, normal, UV), automatic face normal generation, local AABB computation, and 5 procedural primitives: `Cube`, `Plane`, `Sphere`, `Cylinder`, and `Pyramid`.
- Added zero-dependency Wavefront `.obj` parser (`Assets/ObjLoader`) supporting `v`, `vt`, `vn`, `f` (triangles, quads, n-gons fan-triangulated, negative indices) with validation.
- Added `AssetManager` for cached primitive reuse, OBJ importing, and unused-asset cleanup.
- Added Editor Assets panel with OBJ import UI and cache management.
- Added automated `MathTest` and `AssetsTest`.

## [0.14.8] — Complete Profiler Integration

- Extended `Profiler` with frame-time history ring buffer, min/max/average frame time metrics, `RenderStats` (object count, visible objects, draw calls, vertices, triangles, mesh cache count, active lights), and `ScopedTimerMs`.
- Wired `RenderStats` and physics/render/UI timing breakdowns into `Engine` and `Renderer`.
- Added live Editor Profiler panel with `ImGui::PlotLines` frame-time graph.
- Expanded `ProfilerTest` coverage.

## [0.14.7.2] — Engine Profiler Integration

- Integrated the Profiler into the Engine main loop.
- Recorded raw frame duration before delta-time clamping.
- Exposed mutable and read-only profiler access via `Engine::getProfiler()`.

## [0.14.7.1] — Core Engine Profiler

- Added standalone `Profiler` class with rolling-window FPS and frame-time measurement.
- Added validation for invalid frame-time samples and automated `ProfilerTest`.

## [0.14.6] — Atomic Scene Saving & Regression Testing

- Implemented atomic temp-file scene saving with platform-specific replacement and cleanup.
- Expanded `SceneSerializerTest` and integrated CTest.

## [0.14.5] — Scene Browser & Automatic Storage

- Added `SceneStorage` for `%LOCALAPPDATA%\HorizonEngine\Scenes\`.
- Added Scene Browser, Save/Save As, filename validation, and `SceneStorageTest`.

## [0.14.0 – 0.14.4] — Scene Serialization & Editor Management

- Added `HORIZON_SCENE 1` serialization, stable numeric GameObject IDs, temp-World safe loading, and unsaved-change protection.

## [0.13.0] — First Integrated Scene Editor

- Added Dear ImGui Scene Hierarchy, Inspector, object creation/deletion, and material color editing.
