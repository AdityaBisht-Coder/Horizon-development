# Horizon Engine — Vehicle Animation & Runtime Integration Architecture

**Engine Version:** `0.39.2` (C++20, OpenGL 3.3 Core, GLFW, Dear ImGui, CoreCLR C# ABI v4)  
**Scope:** Reusable, data-driven vehicle visual animation system decoupled from simulation physics and specific 3D model conventions.

---

## 1. Phase 1 — Repository Investigation Report

### 1.1 Existing Capabilities (Verified in Source)
| Subsystem | Key Files | Existing Capability |
|---|---|---|
| **Scene Graph** | `include/horizon/Scene/World.hpp`, `GameObject.hpp`, `Transform.hpp`, `src/Scene/World.cpp` | Parent-child hierarchy via `parentId`, cycle-checked `reparentObject()`, `getWorldModelMatrix()`, `getChildren()`, `isEntityAlive()`, `getRevision()`, `findObjectById()`, `findObjectByName()`. `Transform` stores local `position`, Euler `rotation` (degrees, `R = Rz * Ry * Rx`), and `scale`. |
| **glTF/GLB Importer** | `include/horizon/Assets/GltfLoader.hpp`, `src/Assets/GltfLoader.cpp`, `AssetManager.cpp` | `GltfImportData::nodes` preserves **every** node name, empty transform parent/pivot node (`mesh == nullptr`), local TRS transform, `parentNodeIndex`, material, and embedded texture key. |
| **Animation Core** | `include/horizon/Animation/AnimationSystem.hpp`, `src/Animation/AnimationSystem.cpp` | `Quat` matching Horizon `Rz * Ry * Rx` order, glTF `AnimationClip`/`AnimationPlayer`, `GltfAnimationLoader`, CPU skinning, and stateless `ProceduralAnimation` helpers (`applyWheelSpin`, `applySteeringAngle`, `applySuspensionOffset`). |
| **Vehicle Physics** | `include/horizon/Physics/VehiclePhysics/*`, `include/horizon/Physics/Jolt/*` | Dual-backend 120 Hz vehicle simulation (`Horizon` default + `Jolt v5.7.0` opt-in). Exposes rich telemetry POD (`ScriptVehicleTelemetry`, `476` bytes, 4 wheel slots with `compression`, `steerAngleDeg`, `angularVelocity`, `spinAngleDeg`, `grounded`). |
| **Material / Lights** | `include/horizon/Scene/Material.hpp` | `emissiveColor`, `emissiveIntensity`, `emissionEnabled` are directly supported by the OpenGL 3.3 Core PBR renderer. |
| **C# Scripting (ABI v4)** | `include/horizon/Scripting/ScriptInterop.hpp`, `managed/Horizon.Core/EngineApi.cs`, `managed/Horizon.Runtime/ScriptHost.cs` | Stable `uint64_t` entity handle callbacks: `findChildByName`, `getPosition`/`setPosition`, `getRotation`/`setRotation`, `getWorldPosition`, `vehicleGetTelemetry`, `GameBehaviour` lifecycle. |
| **Config Format Convention** | `include/horizon/Physics/VehiclePhysics/VehicleConfig.hpp` | Clean, zero-dependency human-readable `.hveh` key-value configuration files with `sanitize()`, `saveToFile()`, and `loadFromFile()`. |

### 1.2 Missing Capabilities
1. **Data-driven vehicle animation binding asset (`.hvanim`):** No configuration format mapping arbitrary model node names, local axes, pivot offsets, limits, speeds, and scales outside engine core.
2. **Scoped & cached node-binding resolver:** `World::findObjectByName` is a linear scan over all scene objects and is ambiguous when multiple instances of the same vehicle GLB exist in one scene.
3. **Rest-pose-anchored procedural rig controller:** Existing `ProceduralAnimation::applyWheelSpin` and `applySteeringAngle` mutate `Transform` directly without storing rest poses, risking accumulated drift or broken offsets when models have non-zero rest rotations/positions.
4. **Full vehicle component coverage:** No reusable controller for doors, bonnet, boot, pedals (rotation or translation), gear lever, dashboard needles (speed/RPM/fuel/temp), wipers, or emissive lighting channels (headlights, brake lights, reverse lights, blinkers).
5. **C# visual controller API:** `Horizon.Core` exposes vehicle *physics* telemetry (`Vehicle.GetTelemetry`), but provides no reusable zero-allocation visual rig / animation controller.

### 1.3 Key Architectural Decision — C# Integration
- **Alternative A (Native C-ABI v5 bump):** Add 12+ new function pointers to `HorizonNativeApi` and `ScriptHost.cs`. Risks ABI churn and requires duplicating state structs across the native/managed boundary.
- **Alternative B (Recommended — Native C++20 Module + Zero-ABI-Break C# `VehicleVisualRig`):**
  - Implement the complete reusable native C++20 `VehicleAnimationConfig` + `VehicleAnimationController` under `include/horizon/Animation/` and `src/Animation/` (for C++ runtime, tests, and future Editor Inspector previews).
  - Implement a matching, lightweight, zero-allocation C# `VehicleVisualController` / `VehicleAnimationState` / `VehicleHingeRig` in `managed/Horizon.Core/VehicleAnimation.cs` built strictly on **existing ABI v3/v4** primitives (`FindChildByName`, cached `ulong` entity IDs, `Transform`, `Vehicle.GetTelemetry`).
  - **Outcome:** **100% ABI v4 binary compatibility**, zero changes to `ScriptHost.cs` unsafe tables, zero per-frame GC allocations, and zero changes to `SceneSerializer` or `GltfLoader`.

### 1.4 Compatibility Risks & Mitigations
- **Risk:** Multiple instances of the same vehicle GLB share identical child node names (e.g. `Bonnet_Pivot`).  
  **Mitigation:** Always resolve bindings **scoped inside each vehicle root's subtree** using BFS/DFS restricted to descendants of `rootEntityId` (never global `World::findObjectByName`!).
- **Risk:** Repeated `World::findObjectById` lookups or destroyed entities.  
  **Mitigation:** Cache resolved `uint64_t` IDs **and** track `World::getRevision()` so stale bindings automatically invalidate or re-resolve without dangling pointers or crashes.
- **Risk:** Accumulated Euler drift at variable frame rates.  
  **Mitigation:** Capture each bound node's **initial rest `Transform` (`restPosition`, `restRotationDeg`)** at bind time. Compute every animated frame strictly as `restPose + deltaFromNormalizedState` (except wheel spin which wraps cleanly `fmod(angle, 360.0f)`!).
- **Risk:** Model origin is not the hinge/pivot point.  
  **Mitigation:** Support an optional `pivotOffsetLocal` on `PartBinding`: compute the exact rotated position around the local offset `p_out = restPos + pivot - R(delta) * pivot`, keeping the hinge line 100% stationary even without re-exporting mesh origins!

### 1.5 Recommended Implementation Sequence
1. Native C++20 `VehicleAnimation.hpp/.cpp` (`VehiclePartBinding`, `VehicleLightBinding`, `VehicleAnimationConfig` with `.hvanim` load/save/sanitize, `VehicleAnimationState`, `VehicleAnimationController`, `VehicleBindingReport`).
2. Update `CMakeLists.txt` (`HORIZON_CORE_SOURCES`, `VehicleAnimationTest`, `Horizon.Core` managed build).
3. Add `managed/Horizon.Core/VehicleAnimation.cs` (zero-ABI-break C# API).
4. Add sample `.hvanim` configs (`config/vehicles/generic_example.hvanim` and `config/vehicles/valiant_gt_v05.hvanim`).
5. Add comprehensive automated CTest suite (`tests/VehicleAnimationTest.cpp`) covering all 14 required test scenarios + synthetic multi-instance vehicle + CPU benchmark.
6. Verify Release & Debug builds, all CTest suites, and document future Editor Inspector work.

---

## 2. Phase 7 — Future Horizon Editor Integration Plan (Out of Scope for This Task)

The native `VehicleAnimationConfig` and `VehicleAnimationController` are designed to plug cleanly into a future **Vehicle Animation Inspector Panel** inside `Editor.cpp` without changing engine internals:
- Vehicle Root picker (`GameObject` ID) + `.hvanim` Load/Save buttons.
- Drag/dropdown assignment for wheels, steering pivots, calipers, suspension corners, steering wheel, doors, bonnet, boot, pedals, gear lever, needles, wipers, and light nodes.
- Per-part sliders for axis, pivot offset, min/max angle or travel, speed, and invert toggle.
- Live **Editor Preview Scrubbers** (steering `-1..+1`, throttle `0..1`, brake `0..1`, suspension compression, gear selector, RPM, speed, door/bonnet/boot open toggles, blinker/headlight toggles) calling `controller.update(world, dt)` directly without starting Play Mode or physics.
- Node validation badges (`Bound`, `Missing Optional`, `Invalid Axis`) powered by `VehicleAnimationController::getBindingReport()`.

*(Intentionally kept out of `Editor.cpp` during this architecture task to preserve editor stability and keep scope focused.)*

---

## 3. Implementation Summary (Delivered)

| Deliverable | File | Notes |
|---|---|---|
| **Architecture Report & Plan** | `documentation/HORIZON_VEHICLE_ANIMATION_ARCHITECTURE.md` | This document |
| **Native C++20 Module** | `include/horizon/Animation/VehicleAnimation.hpp`, `src/Animation/VehicleAnimation.cpp` | `VehiclePartBinding`, `VehicleLightBinding`, `VehicleAnimationConfig` (`.hvanim` load/save/sanitize), `VehicleAnimationState`, `VehicleAnimationController`, `VehicleBindingReport` |
| **C# Scripting API (Zero ABI Break)** | `managed/Horizon.Core/VehicleAnimation.cs` | `VehicleIndicatorMode`, `VehiclePartMotion`, `VehiclePartRig`, `VehicleVisualController : GameBehaviour` — built strictly on existing ABI v3/v4 calls |
| **Sample Configurations** | `config/vehicles/generic_example.hvanim`, `config/vehicles/valiant_gt_v05.hvanim` | Reusable data-driven profiles outside engine core |
| **Build Integration** | `CMakeLists.txt` | Added `VehicleAnimation.cpp`, `VehicleAnimation.cs`, and `VehicleAnimationTest` target |
| **Automated Test Suite** | `tests/VehicleAnimationTest.cpp` | Covers all 14 required test scenarios + light channels + 50-vehicle benchmark |

---

## 4. Verification Results (Actual Executed Commands)

- **Release Build (`build/release`):** **PASS** — `Horizon.exe`, `Horizon.Core.dll`, `Horizon.Runtime.dll`, `SkyCollectorCS.Scripts.dll`, and all test executables built cleanly with **zero MSVC `/W4` warnings**.
- **Debug Build (`build/development`):** **PASS** — `Horizon.exe` and `HorizonManaged` built cleanly with **zero warnings** *(note: `build/development` is configured with `BUILD_TESTING=OFF`, so test executables were only generated/run in `build/release`)*.
- **Release CTest Suite:** **`28/28` passed (`100%`, `24.45 s`)** including `VehicleAnimationTest` (`0.62 s`), `AnimationAndCameraV373Test`, `VehiclePhysicsV390Test`, `JoltPhysicsTest`, `JoltRuntimeTest`, `ScriptingTest`, `GltfV372Test`, and all regression tests.
- **CPU Benchmark (`VehicleAnimationTest.exe` Release):**
  - `50 concurrent vehicles × 200 frames` (`1,250+` scene objects): **`36.301 µs/vehicle/frame`** (`1,815.05 µs` total/frame).
  - *Honest bottleneck note:* `World::findObjectById()` performs a linear scan over `World::objects`. Adding an `O(1)` ID-to-pointer index inside `World` (future optimization) would reduce multi-vehicle cost by >10×.

---

## 5. Blender Vehicle Validation Workflow (Importer-Agnostic)

To validate any independently generated Blender vehicle GLB with Horizon Engine:
1. Export with **glTF 2.0 (`GLB`, `+Y up`, apply modifiers, pack textures)** keeping animated parts (doors, bonnet, boot, steering pivots, wheel-spin pivots, suspension corners, steering wheel, pedals, gear lever, needles, wipers) as separate objects with exact hinge/rotation origins.
2. Load through `AssetManager::loadGltfScene` and confirm `0` warnings and preserved parent-child hierarchy.
3. Author or copy a `.hvanim` profile mapping the asset's exact node names, local axes, pivot offsets (if node origin != hinge axis), limits, speeds, and light materials.
4. Bind with `VehicleAnimationController::bind(world, rootEntityId, config)` and inspect `getBindingReport()` for missing/invalid bindings before driving gameplay.

---

## 6. Remaining Limitations (Honest)

1. **Not yet wired into Horizon Drive gameplay:** `VehicleAnimationController` and C# `VehicleVisualController` are implemented, compiled, and unit-tested against synthetic hierarchies — not yet attached to a live Horizon Drive `.hscene` with Valiant GT v0.5 and Jolt physics telemetry.
2. **C# API uses existing ABI v3/v4:** `VehicleVisualController` avoids breaking `ScriptInterop.hpp` ABI v4, meaning it currently reads/writes node transforms through individual `EngineBridge` calls rather than a single batched native `.hvanim` C-ABI v5 call.
3. **No live Editor Inspector UI yet:** Visual authoring/scrubbing inside `Editor.cpp` is planned as Phase 7 follow-up work (documented in Section 2).
4. **C# `VehicleAnimation.cs` verified by Roslyn compile:** Managed compilation into `Horizon.Core.dll` succeeded cleanly; an end-to-end CoreCLR unit test invoking `VehicleVisualController.Update()` specifically has not yet been added to `ScriptingTest`.
5. **World ID lookup scaling:** `World::findObjectById()` is `O(N)`; fine for 1–10 vehicles, worth indexing for large traffic scenes (50+ vehicles).

