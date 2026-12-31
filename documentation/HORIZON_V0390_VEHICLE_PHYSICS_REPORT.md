# Horizon Engine v0.39.0 — Vehicle Physics & Dynamics Technical Report

**Version:** `0.39.0` (upgraded from `0.38.0`)  
**Branch:** `media/horizon-official-trailer`  
**Scripting ABI:** `kScriptingAbiVersion = 4` (append-only; preserves all v1–v3 offsets)  
**Scene Format:** `kSceneFormatVersion = 2` (100% preserved)  
**Vehicle Config Format:** `HORIZON_VEHICLE 1` (`.hveh`)  
**Hardware Tested:** Intel® Arc™ 130T GPU (8 GB), OpenGL 3.3 Core, .NET `10.0.11` CoreCLR runtime

---

## 1. Architecture & Source Files

All new vehicle dynamics code lives in a dedicated, dependency-light module integrated directly with Horizon's existing C++20 `PhysicsWorld`, `AnimationSystem::Quat`, `Renderer`, `Editor`, and CoreCLR C# scripting host:

| File | Responsibility |
|---|---|
| `include/horizon/Physics/VehiclePhysics/VehicleConfig.hpp`, `src/Physics/VehiclePhysics/VehicleConfig.cpp` | Reusable, sanitized, serializable (`HORIZON_VEHICLE 1` `.hveh`) vehicle configuration + `defaultRoadCarConfig()` factory. |
| `include/horizon/Physics/VehiclePhysics/VehicleBody.hpp`, `src/Physics/VehiclePhysics/VehicleBody.cpp` | 6-DOF rigid-body chassis with box inertia tensor, world-space inverse inertia `R I⁻¹ Rᵀ`, `horizon::Quat` orientation, semi-implicit Euler integration, `prev`/`curr` interpolation snapshots, and impulse/force application at world points. |
| `include/horizon/Physics/VehiclePhysics/VehicleWheel.hpp`, `src/Physics/VehiclePhysics/VehicleWheel.cpp` | Per-wheel runtime contact, suspension travel, steering, spin angle, angular velocity, slip, forces, lock, and ABS state. |
| `include/horizon/Physics/VehiclePhysics/VehicleSuspension.hpp`, `src/Physics/VehiclePhysics/VehicleSuspension.cpp` | `IVehicleSurfaceQuery` interface + independent spring-damper suspension evaluation (asymmetric bump/rebound damping, bump stops) + axle anti-roll bars. |
| `include/horizon/Physics/VehiclePhysics/VehicleTire.hpp`, `src/Physics/VehiclePhysics/VehicleTire.cpp` | Simplified Pacejka Magic Formula longitudinal/lateral tire model with load sensitivity, rolling resistance, handbrake grip drop, and friction-ellipse combined limit. |
| `include/horizon/Physics/VehiclePhysics/VehicleDrivetrain.hpp`, `src/Physics/VehiclePhysics/VehicleDrivetrain.cpp` | Piecewise-linear RPM→Nm torque curve, clutch launch floor, `FWD`/`RWD`/`AWD` torque split, manual & automatic shifting with hysteresis & shift delay, service brake bias, handbrake torque, and ABS-ready modulation. |
| `include/horizon/Physics/VehiclePhysics/VehiclePhysics.hpp`, `src/Physics/VehiclePhysics/VehiclePhysics.cpp` | Orchestrator running a **120 Hz** fixed-timestep accumulator (`maxSubSteps = 8`), Ackermann steering geometry, aero drag/downforce, guardrail/static-box/vehicle-pair impulse collisions, debug line generation, and `PhysicsWorldSurfaceQuery`. |
| `tests/VehiclePhysicsV390Test.cpp` | 25th CTest suite verifying rigid-body, suspension, tire, drivetrain, steering, weight transfer, FPS independence, collisions, `.hveh` serialization, `raycastMeshes()`, and solver micro-benchmark. |
| `video/HorizonDriveShowcase60/tools/horizon_drive_v390.cpp` | Playable `v0.39.0` launcher (`--play`, `F3` debug gizmos) + 10-scenario gameplay validator (`--validate`) combining `v0.38.0` instanced forest + `v0.39.0` 120 Hz vehicle physics + CoreCLR ABI v4. |

---

## 2. Physics Equations & Numerical Methods

- **Rigid-Body Integration (120 Hz Semi-Implicit Euler):**
  - Linear: $\mathbf{v}_{t+1} = \mathbf{v}_t + \frac{\mathbf{F} + m\mathbf{g}}{m}\,\Delta t$
  - Angular: $\boldsymbol{\omega}_{t+1} = \boldsymbol{\omega}_t + (\mathbf{R}\mathbf{I}_{\text{local}}^{-1}\mathbf{R}^T\boldsymbol{\tau})\,\Delta t$
  - Position (COM-centered): $\mathbf{c}_{t+1} = \mathbf{c}_t + \mathbf{v}_{t+1}\,\Delta t$
  - Orientation (quaternion derivative): $\mathbf{q}_{t+1} = \text{normalize}\!\left(\mathbf{q}_t + \frac{1}{2}\Delta t\,(\boldsymbol{\omega}_{t+1}, 0)\otimes\mathbf{q}_t\right)$
  - Fixed-step accumulator (`1/120 s`, `maxSubSteps = 8`) with `prev`/`curr` lerp/slerp interpolation keeps trajectories FPS-independent (`30`, `60`, and `144 FPS` match cleanly in `VehiclePhysicsV390Test`).
- **Four-Wheel Suspension & Anti-Roll:**
  - $F_s = \max\!\left(0,\; k\cdot c + d_{\text{bump/rebound}}\cdot \dot{c} + F_{\text{bumpStop}} \pm k_{\text{ARB}}\,(c_L - c_R)\right)$
  - Applied at each wheel's world attachment point (`addForceAtPoint`), naturally generating **pitch squat/dive**, **cornering roll**, and **dynamic normal-load weight transfer**.
- **Pacejka-Style Tire Model & Friction Ellipse:**
  - Slip ratio $\kappa = \text{clamp}\!\left(\frac{\omega r - v_x}{\max(|v_x|, |\omega r|, v_0)},\,-2,\,2\right)$, slip angle $\alpha = \text{atan2}\!\left(v_y,\,\max(|v_x|, v_0)\right)$
  - Magic Formula: $F = F_{\max}\sin\!\left(C\arctan\!\left(Bx - E(Bx - \arctan(Bx))\right)\right)$ with load sensitivity $\mu(F_z)$.
  - Combined constraint: if $(F_x/F_{x,\max})^2 + (F_y/F_{y,\max})^2 > 1$, both components are radially scaled onto the unit friction ellipse.
- **Ackermann Steering:** Inner front angle $\theta_i = \arctan\!\left(\frac{L}{R - T/2}\right)$, outer front angle $\theta_o = \arctan\!\left(\frac{L}{R + T/2}\right)$, speed-sensitive max steer angle, plus smooth auto-return.
- **Collisions:** Impulse-based barrier/guardrail response with penetration correction, restitution, Coulomb friction, and angular torque (`r × j`), plus static AABB and vehicle-to-vehicle collisions.
- **Mesh Raycasting (`PhysicsWorld::raycastMeshes()`):** Möller–Trumbore triangle intersection with world-AABB broadphase, automatically ignoring the vehicle root entity and all its descendant wheel/body meshes.

---

## 3. C# Scripting Integration (ABI v4)

- Bumped `kScriptingAbiVersion = 4` (strictly append-only at the end of `HorizonNativeApi`).
- Wired `ScriptEngine::fixedUpdateScripts()` + `stepAllVehicles()` + `syncAllVehiclesToTransforms()` into a genuine **120 Hz fixed-timestep accumulator** in `src/Core/Engine.cpp`.
- Added tightly packed `ScriptVehicleWheelTelemetry` (`92 B`) and `ScriptVehicleTelemetry` (`476 B`) with `static_assert` layout verification matching `managed/Horizon.Runtime/ScriptHost.cs`.
- Exposed safe C# `Horizon.Core.Vehicle` API (`Create`, `Destroy`, `SetInputs`, `Reset`, `GetTelemetry`, `SetAutomaticTransmission`, `SetGear`, `SyncToTransform`, `Step`) + `VehicleTelemetryData` / `WheelTelemetryData` structs.
- `HorizonDriveController.cs` was completely rewritten to remove ALL spline/lane-offset arcade driving (`roadS` / `laneOffset` eliminated). `EvalSpawnPose()` runs once inside `Start()` strictly to place the car at its initial spawn point; all subsequent motion, steering, suspension travel, body pitch/roll, and wheel spin come directly from `VehiclePhysics`.

---

## 4. Performance Measurements

- **Isolated 120 Hz Solver Micro-Benchmark (`VehiclePhysicsV390Test`, Release):**
  - `12,000` fixed 120 Hz steps (`100` simulated seconds): **`29.39 ms` total = `2.45 µs / step`** (`~0.03%` of one `8.33 ms` 120 Hz step budget, zero heap allocations per step).
- **10-Scenario Real Road Gameplay Validation (`horizon_drive_v390.exe --validate`, `.NET 10.0.11`, Intel Arc 130T):**
  *(Road surface query evaluates the full 225-sample polyline per wheel raycast in the validator harness, hence `~1.0–1.49 ms/step` compared to `2.45 µs/step` for the solver itself.)*

| # | Scenario | End Speed (Max) | Gear | RPM | Grounded | Collision | Avg Step |
|---|---|---:|---:|---:|---:|---:|---:|
| 1 | Straight Launch | `8.3 km/h` (`15.5`) | 4 | 4165 | 2/4 | no | `0.98 ms` |
| 2 | Gentle Curve | `19.3 km/h` (`19.3`) | 2 | 5503 | 4/4 | no | `1.30 ms` |
| 3 | Tight Curve + Handbrake | `0.3 km/h` (`0.3`) | 1 | 1860 | 4/4 | no | `1.39 ms` |
| 4 | Uphill Climb | `40.5 km/h` (`43.0`) | 1 | 4396 | 4/4 | no | `1.31 ms` |
| 5 | Downhill Brake | `40.3 km/h` (`40.3`) | R (-1) | 6722 | 3/4 | no | `1.27 ms` |
| 6 | Road Acceleration | `14.2 km/h` (`15.1`) | 4 | 2528 | 4/4 | no | `1.06 ms` |
| 7 | Hard Braking Stop (`+3.0s brake`) | `31.3` → **`0.0 km/h`** | 2 | 2500 | 4/4 | no | `1.30 ms` |
| 8 | Uneven Bump Test | `24.4 km/h` (`24.4`) | 1 | 2921 | 4/4 | no | `1.48 ms` |
| 9 | Guardrail Contact | `0.1 km/h` (`17.5`) | 1 | 2180 | 4/4 | **HIT** | `1.49 ms` |
| 10 | Static Obstacle Hit | `9.6 km/h` (`47.7`) | 3 | 2446 | 4/4 | **HIT** | `1.37 ms` |

---

## 5. Visual Validation Screenshots (`1920×1080`, OpenGL 3.3 Core)

- [v390_01_chase_physics.png](assets/v0390_validation/v390_01_chase_physics.png) — Physics-driven chase view (`33.9 km/h`, `4/4` grounded, `-6.0°` steer) in the `v0.38.0` dense instanced forest with `Exp2` dusk fog.
- [v390_02_debug_gizmos.png](assets/v0390_validation/v390_02_debug_gizmos.png) — Live debug wireframe overlay: antique-brass chassis collision box, red COM cross, green suspension rays, white contact ticks, and blue tire force arrows.
- [v390_03_wheel_ackermann.png](assets/v0390_validation/v390_03_wheel_ackermann.png) — Close-up showing the tire bottom kissing the asphalt surface cleanly after fixing `evalRoadOrTerrainY()`, with live Ackermann steering and spinning Audi TT RS brake assembly.
- [v390_04_valley_drive.png](assets/v0390_validation/v390_04_valley_drive.png) — Elevated valley tracking view across the mountain road with shadows, guardrails, and distant fogged peaks.

---

## 6. Build & Automated Test Verification

| Configuration | Compiler Warnings (`/W4`) | CTest Result |
|---|---|---|
| Release (`build/release`) | **0 warnings, 0 errors** | **25 / 25 passed (`100%`, `14.96 s`)** |
| Debug (`build/development`) | **0 warnings, 0 errors** | **25 / 25 passed (`100%`, `55.49 s`)** |

---

## 7. Known Limitations & Future Work

- **Road Surface Spatial Acceleration:** In `horizon_drive_v390.cpp`'s custom `RoadTerrainSurfaceQuery`, `evalRoadOrTerrainY()` scans 225 polyline samples per wheel raycast (`~1.2 ms/step`); caching a uniform road grid or BVH would drop that query near the `2.45 µs/step` solver cost.
- **Uncontrolled Automated Scenarios:** In the headless `--validate` sweep (open-loop constant steering inputs without a human/AI steering controller), aggressive straight/turn holds inevitably push the car onto steep road shoulders or guardrails (`w=2/4` on Scenario 1 and `w=3/4` on Scenario 5), confirming genuine free driving rather than spline locking.
- **Tire Model Scope:** Uses a steady-state simplified Pacejka Magic Formula without transient tire relaxation-length differential equations, tire temperature/wear, or deformable terrain/gravel surface presets.
- **Audio & Animation:** Engine RPM/tire-screech procedural sound hooks in `AudioEngine` and full `AnimationSystem.cpp` editor wiring remain deferred to future milestones; `HorizonTools` Blender integration and cascaded shadow maps (CSM) are also out of scope for `v0.39.0`.
- **Single-Map Shadows & Non-Indexed Meshes:** Inherited from `v0.38.0` (single texel-snapped PCF map, no EBO indexing, `InstancedGroup` runtime-only C++ API).
