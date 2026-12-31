# Horizon Engine v0.39.1 — Jolt Physics v5.7.0 Evaluation Report

**Version:** `0.39.1` (experimental prototype; default backend remains **Horizon Physics `v0.39.0`**)  
**Pinned Dependency:** [JoltPhysics](https://github.com/jrouwe/JoltPhysics) **`v5.7.0`** (`cf16769bb0ede9c45d57d06068ff0689e9702f5c`)  
**License:** MIT License (`third_party/JoltPhysics_LICENSE.txt`)  
**C-ABI / Scene Compatibility:** `kScriptingAbiVersion = 4` (unchanged!) · `kSceneFormatVersion = 2` (unchanged!)  
**Hardware:** Intel® Arc™ 130T GPU (8 GB), OpenGL 3.3 Core

---

## Recommendation: **CONDITIONAL GO**

Jolt Physics `v5.7.0` integrates cleanly into Horizon Engine with a **strictly isolated MIT-licensed static library**, zero GPU compute requirements, **`0.00 mm` stationary suspension bounce**, **`0.049 ms` (`49 µs`)** per 120 Hz step directly against the full `MountainRoad` + `HimalayanTerrain` triangle `MeshShape` BVHs, **`98.4 FPS`** live at `1920×1080` PBR, and only **`+1.5–2.3 MB`** RAM overhead.

It is rated **CONDITIONAL GO** (rather than immediate full migration) for three concrete, evidence-based reasons:
1. **Body-roll feel needs tuning:** With `mEnableSuspensionForcePoint = true` near `COM - 0.12 m` and current anti-roll stiffness, Jolt produced only **`0.03°`** cornering roll (vs Horizon `6.52°`). Lowering/disabling the fixed force point override and softening ARBs is needed for convincing sports-car weight transfer visuals.
2. **Runtime C# dispatch wiring:** While `ScriptEngine::setPhysicsBackend()` explicitly selects `Horizon` vs `Jolt` (with zero silent fallback) and `JoltVehicleTelemetry::toHorizonTelemetry()` maps cleanly to Horizon's C-ABI v4 struct layout, live `ScriptEngine::createVehicle()`/`stepAllVehicles()` routing into `JoltPhysicsWorld` inside `Horizon.exe` play mode is **not** yet connected (only tested via `HorizonJolt` C++ API, `JoltPhysicsTest`, and `horizon_jolt_compare.exe`).
3. **Low-speed slip metric & launch tuning:** Jolt's native `mLongitudinalSlip` reports raw `(w*r - v_long)/|v_long|` (`peakRearSlip = 687.71` near standstill), which should be regularized for telemetry/ABS displays, and RWD launch traction/ratio tuning needs playtest feel validation alongside Horizon `v0.39.0`.

---

## 1. Architecture & Dependency Integration

| Component | Path | Notes |
|---|---|---|
| **Pinned License** | `third_party/JoltPhysics_LICENSE.txt` | Official MIT License (`Copyright 2021 Jorrit Rouwe`). |
| **Backend Enum & Surfaces** | `include/horizon/Physics/PhysicsBackend.hpp` | `PhysicsBackendType` (`Horizon` default, `Jolt` experimental) + `SurfaceMaterialType` (`DryAsphalt` `1.05`, `WetAsphalt` `0.68`, `Gravel` `0.58`, `Grass` `0.45`, `Dirt` `0.52`). |
| **Public Jolt Facade** | `include/horizon/Physics/Jolt/JoltPhysicsBackend.hpp` | Pure PIMPL interface — **zero `<Jolt/...>` header leaks** into any existing Horizon header! |
| **Internal Jolt Layer** | `src/Physics/Jolt/JoltPhysicsInternal.hpp` | Shared private header containing `toJolt`/`fromJolt`, `HorizonBPLayerInterface`, `HorizonObjectLayerPairFilter`, `HorizonContactTracker`, and `HorizonJoltDebugRenderer` (`JPH::DebugRendererSimple`). |
| **Backend / World / Vehicle / Adapter** | `src/Physics/Jolt/JoltPhysicsBackend.cpp`, `JoltPhysicsWorld.cpp`, `JoltVehicle.cpp`, `JoltPhysicsAdapter.cpp` | Compiled into isolated static library `HorizonJolt` behind `-DHORIZON_ENABLE_JOLT=ON`. |
| **CMake Configuration** | `CMakeLists.txt` | `USE_STATIC_MSVC_RUNTIME_LIBRARY=OFF` (`/MD`), `OVERRIDE_CXX_FLAGS=OFF`, `INTERPROCEDURAL_OPTIMIZATION=OFF`, `FLOATING_POINT_EXCEPTIONS_ENABLED=OFF`, `JPH_USE_DX12/VK/MTL/CPU_COMPUTE=OFF`, `DEBUG_RENDERER_IN_DEBUG_AND_RELEASE=ON`, `PROFILER_IN_DEBUG_AND_RELEASE=OFF`, all Jolt samples/tests OFF. Reproducible fallback to `GIT_TAG cf16769bb0ede9c45d57d06068ff0689e9702f5c`. |
| **Backend Selector** | `include/horizon/Scripting/ScriptEngine.hpp`, `src/Scripting/ScriptEngine.cpp`, `src/Editor/Editor.cpp` | Explicit selector (`Horizon Physics (Default)` / `Jolt Physics v5.7.0 (Experimental)`), reports clear error if Jolt is disabled, **never** silently falls back. |
| **Tests & Benchmarks** | `tests/Physics/Jolt/JoltPhysicsTest.cpp`, `benchmarks/Physics/Jolt/horizon_jolt_compare.cpp` | 26th CTest suite + full A/B benchmark & 1920×1080 Horizon Drive `MeshShape` validator. |

### How to Disable / Roll Back Jolt Completely
Reconfigure with `-DHORIZON_ENABLE_JOLT=OFF` — Horizon compiles cleanly without Jolt, `PhysicsBackendType::Horizon` remains the default, and selecting Jolt reports an explicit error without silently substituting another backend.

---

## 2. How to Update Jolt in the Future
1. Fetch the desired stable release tag and record its **exact full 40-char commit SHA** (`git ls-remote --tags https://github.com/jrouwe/JoltPhysics.git`).
2. Update `GIT_TAG` in `CMakeLists.txt`, update `build/_deps/jolt-src` (or delete it to trigger clean `FetchContent`), and update `getPinnedVersion()` / `getPinnedCommit()` in `JoltPhysicsBackend.hpp`.
3. Update `third_party/JoltPhysics_LICENSE.txt` if upstream changed attribution.
4. Rebuild both Release and Debug, run `JoltPhysicsTest` + full CTest, and re-run `horizon_jolt_compare.exe`.

---

## 3. Apples-to-Apples A/B Comparison (`1420 kg`, Dry Asphalt `μ=1.05`, `120 Hz`)

Measured directly by `benchmarks/Physics/Jolt/horizon_jolt_compare.cpp` on the same machine & vehicle config:

| Metric | Horizon `v0.39.0` (AWD) | Jolt `v5.7.0` (RWD) | Jolt `v5.7.0` (AWD) |
|---|---:|---:|---:|
| **Stationary oscillation (2s after settle)** | `0.17 mm` | **`0.00 mm`** | **`0.00 mm`** |
| **0 → 30 km/h** | `1.15 s` | `2.24 s` | `1.83 s` |
| **0 → 60 km/h** | `2.30 s` | `4.18 s` | `3.37 s` |
| **0 → 100 km/h** | `4.70 s` | `7.22 s` | `5.98 s` |
| **Speed at 10 s** | `150.6 km/h` | `127.0 km/h` | `136.0 km/h` |
| **Braking distance (avg g)** | `75.0 m` (`1.13 g`) | `71.7 m` (`0.84 g`) | `76.3 m` (`0.90 g`) |
| **2.5s right turn yaw / body roll** | `-75.4°` / `6.52°` | `-48.9°` / `0.03°` | `-51.0°` / `0.03°` |
| **Flat-plane CPU step (120 Hz)** | **`1.92 µs`** | `56.95 µs` | `50.62 µs` |
| **Delta RAM (world + vehicle)** | **`+0.1 MB`** | `+2.3 MB` | `+1.5 MB` |

### Surface Friction Check (`JoltPhysicsTest`, 3s full throttle, RWD)
- **Dry Asphalt (`μ=1.05`):** `40.7 km/h`
- **Grass (`μ=0.45`):** `26.9 km/h`

### Full Horizon Drive Mountain Road `MeshShape` Test (Intel Arc 130T, `1920×1080`)
- Loaded **`2` real `MeshShape` BVH bodies** (`MountainRoad` = Dry Asphalt, `HimalayanTerrain` = Dirt) directly from scene GLB meshes with `mActiveEdgeCosThresholdAngle = 0.996195` (~5° seam smoothing).
- **1.5 s road drive:** `speed = 18.1 km/h`, `Gear 1`, `2370 RPM`, **`grounded = 4/4`**, **`step = 0.049 ms` (`49 µs`)** — **~24× faster** than `v0.39.0`'s unaccelerated 225-sample polyline road query (`~1.2 ms`)!
- **Live 45-frame render + 120 Hz Jolt physics:** **`98.4 FPS` (`10.17 ms/frame`)**, working set `1,618 MB`.

---

## 4. Visual Inspection Screenshots (`1920×1080`, OpenGL 3.3 Core)

- [v391_01_jolt_road_chase.png](assets/v0391_jolt/v391_01_jolt_road_chase.png) — Jolt AWD driving directly on `MountainRoad` `MeshShape` (`18.1 km/h`, `4/4` grounded).
- [v391_02_jolt_debug_gizmos.png](assets/v0391_jolt/v391_02_jolt_debug_gizmos.png) — Wireframe overlay: brass chassis box, red COM cross, green suspension rays, and blue contact normals.
- [v391_03_jolt_wheel_contact.png](assets/v0391_jolt/v391_03_jolt_wheel_contact.png) — Close-up confirming exact wheel-to-asphalt triangle contact with zero sinking or seam popping.

---

## 5. Build & Automated Test Status

| Configuration | Compiler Warnings (`/W4`) | CTest Result |
|---|---|---|
| Release (`build/release`) | **0 warnings, 0 errors** in Horizon / `HorizonJolt` | **26 / 26 passed (`100%`, `19.45 s`)** |
| Debug (`build/development`) | **0 warnings, 0 errors** in Horizon / `HorizonJolt`* | **26 / 26 passed (`100%`, `50.15 s`)** |

*\*Upstream Jolt CMake emits harmless `cl : Command line warning D9025 : overriding '/Z7' with '/Zi'` inside `_deps/joltphysics-build/`.*

---

## 6. Known Issues & Next Steps Before Any Migration
1. **Live `ScriptEngine` Jolt Dispatch:** Currently `ScriptEngine::setPhysicsBackend()` selects/tracks the backend and surfaces explicit errors if Jolt is disabled, while `createVehicle()`/`stepAllVehicles()` still invoke `VehiclePhysics` directly pending the next milestone's runtime adapter wiring.
2. **Body-Roll & Ride-Height Tuning:** Jolt's `mEnableSuspensionForcePoint = true` near COM kept roll at `0.03°`, and preload/frequency placed ride height slightly higher than `v0.39.0`. Tune `mSuspensionForcePoint` / `mSuspensionPreloadLength` / anti-roll stiffness in the next iteration.
3. **Low-Speed Slip Normalization:** Regularize Jolt's raw `mLongitudinalSlip` readout when `|v_long| < 1 m/s` before exposing it to UI/ABS logic.
4. **C# Native/Managed Build Note:** Existing C-ABI v4 struct layouts and `Horizon.Core.dll` / `Horizon.Runtime.dll` remained **100% untouched** during this prototype.
5. **MSVC `/Z7` vs `/Zi` Info Warning in Jolt:** Upstream Jolt's CMake emits harmless `cl : Command line warning D9025 : overriding '/Z7' with '/Zi'` inside `_deps/joltphysics-build/` (zero warnings in Horizon's own code and `HorizonJolt`).
