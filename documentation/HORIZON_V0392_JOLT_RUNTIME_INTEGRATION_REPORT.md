# Horizon Engine v0.39.2 — Jolt Physics Runtime Connection Report

- **Engine version:** `0.39.2` (bumped from `0.39.1`; `kScriptingAbiVersion = 4`, `kSceneFormatVersion = 2`)
- **Pinned Jolt Physics:** `v5.7.0` (`cf16769bb0ede9c45d57d06068ff0689e9702f5c`, MIT License in `third_party/JoltPhysics_LICENSE.txt`)
- **Default physics backend:** **`Horizon Physics`** (`PhysicsBackendType::Horizon`) — unchanged
- **GPU / Environment:** Intel(R) Arc(TM) 130T GPU (8 GB), OpenGL 3.3 Core, `.NET 10.0.11` CoreCLR runtime (`Microsoft.NETCore.App/9.0.17` ref pack), MSVC `/W4`

---

## 1. Runtime Connection Architecture

The existing `v0.39.1` `HorizonJolt` static library was connected directly to Horizon Engine's live runtime without rebuilding or redesigning `HorizonJolt`, and without leaking `<Jolt/...>` headers into any public engine header.

### Modified / Added Files
| File | Role in v0.39.2 |
|---|---|
| `include/horizon/Core/Version.hpp`, `CMakeLists.txt` | Bumped active version to `0.39.2`; registered `JoltRuntimeTest` inside `if(HORIZON_ENABLE_JOLT)`. |
| `include/horizon/Scripting/ScriptEngine.hpp` | Added forward-declared PIMPL `std::unique_ptr<JoltRuntimeState> joltState` (zero Jolt headers exposed) and backend-agnostic vehicle runtime methods (`createVehicleForBackend`, `hasVehicle`, `getActiveVehicleCount`, `getVehicleEntityIds`, `setVehicleInputs`, `resetVehicle`, `setVehicleAutoTransmission`, `setVehicleGearIndex`, `getVehicleTelemetry`, `syncVehicleToTransform`, `rebuildJoltStaticWorld`, `isJoltWorldPopulated`). |
| `src/Scripting/ScriptEngine.cpp` | Implemented `JoltRuntimeState` (`JoltPhysicsBackend`, `JoltPhysicsWorld`, `vehicles`, `autoTransmission`, `staticHandles`, `staticWorldPopulated`). Dispatched `setPhysicsBackend()`, `createVehicle()`, `createVehicleForBackend()`, `destroyVehicle()`, `clearVehicles()`, `stepAllVehicles()`, `syncAllVehiclesToTransforms()`, `collectAllVehicleDebugLines()`, `setSharedGuardrails()`, `setSharedStaticBoxes()`, and all **C-ABI v4** `api.vehicle*` callbacks cleanly between Horizon and Jolt. Auto-populates static `MeshShape` road/terrain geometry (excluding vehicle descendants) + guardrail walls + static boxes + `optimizeBroadPhase()`. |
| `include/horizon/Physics/Jolt/JoltPhysicsBackend.hpp`, `src/Physics/Jolt/JoltVehicle.cpp` | Refined suspension force point, anti-roll bar unit conversion, low-speed slip regularization, braking slip curve / ABS gating, and stationary brake-hold delay before auto-reverse. |
| `include/horizon/Engine.hpp`, `src/Core/Engine.cpp`, `src/main.cpp` | Added `--physics horizon|jolt` CLI flag (default `Horizon`; fails explicitly if unavailable with zero silent fallback). Updated debug gizmo checks to use `scriptEngine.getActiveVehicleCount() > 0`. |
| `src/Editor/Editor.cpp` | Updated `Vehicle Physics & Telemetry (v0.39)` panel to iterate `getVehicleEntityIds()` and display live telemetry for **both** Horizon and Jolt backends. |
| `tests/Physics/Jolt/JoltPhysicsTest.cpp` | Added cornering roll (`0.8..15 deg`), low-speed slip regularization (`<= 2.0`), and signed braking speed diagnostics. |
| `tests/Physics/Jolt/JoltRuntimeTest.cpp` | **27th CTest suite** testing real `ScriptEngine` runtime backend switching, duplicate prevention, no fake `VehiclePhysics` wrapper on Jolt, static `MeshShape` + guardrail auto-population, acceleration, gear shift, braking, reset, debug lines, and clean switch back to Horizon. |
| `video/HorizonDriveShowcase60/tools/horizon_drive_v392.cpp` | Live Horizon Drive launcher + 7-point Jolt runtime validator + 1920×1080 screenshot & 12-second H.264 MP4 capture tool (`.exe` built against fresh `v0.39.2` objs + `HorizonJolt.lib` + `Jolt.lib`). |

### Safety Guarantees Verified
- **Zero duplicate vehicle creation:** `createVehicleForBackend()` destroys any existing entry for `entityId` across either backend before creating the new vehicle.
- **Zero double simulation:** Switching backends clears all vehicles owned by the previous backend. `stepAllVehicles()` steps exclusively the active backend.
- **Zero silent fallback:** `setPhysicsBackend(Jolt)` initializes `JoltPhysicsBackend` + `JoltPhysicsWorld` immediately and returns `false` with an explicit error message if Jolt is disabled or fails to initialize.
- **Full compatibility:** Existing C-ABI v4, C# `Horizon.Core.Vehicle` scripts, `.hveh` configs, and `.hscene` v2 scenes remain completely intact; no Jolt types are exposed to C#.

---

## 2. Vehicle Dynamics Refinements (v0.39.1 → v0.39.2)

### Root Cause of Flat `0.03°` Body Roll in v0.39.1
Inspecting Jolt `v5.7.0`'s source (`VehicleConstraint.cpp` lines 291 & 508, `AxisConstraintPart.h` line 305) uncovered two compounding causes:
1. `mEnableSuspensionForcePoint = true` positioned the tire lateral force arm only `0.12 m` below the COM instead of at the ground contact patch (`~0.57 m` below COM).
2. **`VehicleConstraint.cpp` passes `mAntiRollBarImpulse = dLen * mStiffness * dt` directly into `AxisConstraintPart`'s velocity bias (`m/s`), which is then multiplied by `mEffectiveMass` (~quarter-vehicle mass, `355 kg`) inside the solver.** Raw Horizon `N/m` stiffness (`10,500`/`8,500`) therefore behaved ~**`355×`** stiffer than intended!

Dividing `baseConfig.wheels[i].antiRollStiffness` by `quarterMass` (`baseConfig.mass * 0.25f`), switching `mEnableSuspensionForcePoint = false`, setting `mSuspensionPreloadLength = 0.0f`, `suspensionFrequencyHz = 1.50f`, and `suspensionDampingRatio = 0.62f` produced realistic balanced roll and load transfer.

### Before / After Measured Metrics (`JoltPhysicsTest`, RWD Sports Car, 120 Hz)
| Metric | v0.39.1 Baseline | v0.39.2 Tuned | Status |
|---|---|---|---|
| Stationary ride height | `0.15 m` (approx) | `0.1567 m` (`4/4` grounded) | Matched arch height |
| Stationary oscillation | `0.00 mm` | **`0.0000 mm`** | Rock solid |
| 0–30 / 0–60 / 0–100 km/h | `2.24 / 4.18 / 7.22 s` | **`1.77 / 3.33 / 6.03 s`** | Crisp RWD launch |
| Peak rear longitudinal slip | `687.71` (standstill spike) | **`1.53`** (runtime `0.97`) | Regularized `[-2, 2]` |
| Service braking (`~120 → 0 km/h`) | `127 → 0 km/h` in `71.7 m` (`0.84 g`) | **`119.8 → 0.0 km/h` in `56.82 m` (`0.97 g`)** | Improved + `0.75 s` stop-hold before reverse |
| High-speed cornering roll (`58.6 km/h`) | `0.03°` | **`3.56°`** (`dComp = 108.3 mm`, `Fn = [5661, 1316, 5644, 1353] N`) | Realistic body roll & weight transfer |
| Surface friction (`3 s` accel) | — | DryAsphalt `50.5 km/h` vs Grass `35.3 km/h` | Clear surface differentiation |
| 50 s CPU sim benchmark (`6,000` steps) | `56.95 µs/step` | `65.60 µs/step` (Horizon v0.39.0: `2.45 µs/step`) | Lightweight for 120 Hz |

---

## 3. Live Horizon Drive Gameplay Validation (Intel Arc 130T)

Command executed:
```powershell
.\video\HorizonDriveShowcase60\tools\horizon_drive_v392.exe --validate --physics jolt --record
```
Runtime verified: **CoreCLR ABI v4 (`.NET 10.0.11`)**, **`Physics backend switched to Jolt v5.7.0`**, **`MountainRoad` + `HimalayanTerrain` Jolt `MeshShape`**, steel guardrails, and `v0.38.0` instanced environment (`1,200` pines + `2,400` grass tufts + `220` rocks).

| # | Gameplay Check | Live Measured Result |
|---|---|---|
| 1 | Spawn & settle (4.4% grade, handbrake) | `y = 8.4060 m`, `osc = 38.86 mm`, `4/4` grounded |
| 2 | Throttle acceleration (`5.0 s`) | `72.8 km/h`, `maxSlip = 1.03`, `avgStep = 0.1026 ms` |
| 3 | Automatic gear changes | `G0 → G2` (`5,308 RPM`) |
| 4 | Braking & handbrake | `72.8 → 4.5 km/h` (`3 s` brake), HB yaw rate `-0.11 rad/s` |
| 5 | Steering & cornering roll | `55.4 km/h`, `peakRoll = 1.79°`, `4/4` grounded |
| 6 | Road suspension travel | `minComp = 0.039 m`, `maxComp = 0.147 m`, `range = 108.7 mm` |
| 7 | Reset restores stable state | `speed = 2.37 km/h`, `4/4` grounded, `y = 8.447 m` |

- **Live GPU Benchmark (`1280×720`):** **`14.76 ms/frame` (`67.7 FPS`)** on Intel Arc 130T while rendering the full instanced forest + HDR sky + directional shadows + live `120 Hz` Jolt `MeshShape` simulation.

### Captured Screenshots & Gameplay Video
All assets live under `documentation/assets/v0392_jolt_runtime/`:
- `v392_01_jolt_chase.png` (`1920×1080`) — Chase view curving along the Himalayan mountain road at `55.4 km/h` with `-1.79°` body roll.
- `v392_02_jolt_debug.png` (`1920×1080`) — Live Jolt wireframe debug gizmos (chassis box, red COM crosshair, green grounded suspension struts, cyan road contact normals).
- `v392_03_jolt_wheel.png` (`1920×1080`) — Audi TT RS wheel close-up showing crisp ride height and arch alignment.
- `v392_04_jolt_valley.png` (`1920×1080`) — Sweeping valley angle with instanced pines, grass tufts, and mountain peaks.
- `horizon_drive_jolt_demo.mp4` (`1280×720`, `30 FPS`, `12 s`, H.264, `11.8 MB`) — Verified clean decode via `ffmpeg -v error -f null -`.

---

## 4. Build & Automated Test Results

| Configuration | Targets | CTest Result | Compiler Warnings (Horizon / `HorizonJolt`) |
|---|---|---|---|
| **Release** (`build/release`) | All targets + `Horizon` + `HorizonJolt` + `horizon_drive_v392.exe` | **27/27 passed** (`100%`) | **0 warnings** |
| **Debug** (`build/development`) | All targets + `Horizon` + `HorizonJolt` | **27/27 passed** (`100%`, `50.37 s`) | **0 warnings** |

Note: Upstream Jolt `v5.7.0` continues to emit harmless `/D9025` flag-override notices during its own build (unchanged from `v0.39.1`).

---

## 5. Exact Commands to Launch Horizon Drive with Jolt

**Interactive Horizon Drive (live Jolt `v5.7.0` + `ScriptEngine`):**
```powershell
.\video\HorizonDriveShowcase60\tools\horizon_drive_v392.exe --play video/HorizonDriveShowcase60/HorizonDriveShowcase_Project --physics jolt
```
*(Controls: `W`/`S` throttle/brake, `A`/`D` steer, `Space` handbrake, `C` camera, `R` reset, `F3` Jolt debug gizmos, `Esc` exit.)*

**Switch back to Horizon Physics default anytime:**
```powershell
.\video\HorizonDriveShowcase60\tools\horizon_drive_v392.exe --play video/HorizonDriveShowcase60/HorizonDriveShowcase_Project --physics horizon
```

**Launch Horizon Studio Editor directly with Jolt enabled:**
```powershell
.\build\release\Horizon.exe --physics jolt --project video/HorizonDriveShowcase60/HorizonDriveShowcase_Project/HorizonDrive.hproj
```

**Re-run automated 7-point validation & MP4 capture:**
```powershell
.\video\HorizonDriveShowcase60\tools\horizon_drive_v392.exe --validate --physics jolt --record
```

---

## 6. Known Remaining Limitations & Next Steps
- **Default backend unchanged:** `Horizon Physics` (`v0.39.0`) remains default until broader multi-project playtesting is completed.
- **Static mesh classification:** `ScriptEngine::rebuildJoltStaticWorld()` currently identifies static terrain/road colliders by name keywords (`road`, `asphalt`, `track`, `bridge`, `floor`, `ramp`, `platform`, `terrain`, `ground`, `slope`, `dirt`); future releases should use an explicit serialized collider/physics-body component flag.
- **Wheel visual sync:** `horizon_drive_v392.cpp` reads `scripts.getVehicleTelemetry()` directly (matching how `HorizonDriveController.cs` animates `SteerPivot_*` and `Wheel_*` via C# `Vehicle.GetTelemetry()`).
- **Audio & tire skid FX:** Engine RPM pitch, tire screech, and guardrail impact audio triggers are not yet wired into `horizon_drive_v392.cpp`.
- **Single-threaded NMake rebuild time:** Full clean builds across all 27 executables take ~8–11 minutes under NMake; switching to Ninja in a future dev-setup pass would parallelize builds significantly.
