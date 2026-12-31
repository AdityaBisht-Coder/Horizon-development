# Horizon Engine v0.37.3 — Test & Verification Report

**Release Focus:** Modular Animation System, Procedural Vehicle Animation Helpers, and C# Camera / Input / Hierarchy APIs (ABI v3)  
**Branch:** `media/horizon-official-trailer`  
**Date:** 2026-12-28  
**Previous Version:** `0.37.2`  

## Summary of Changes

1. **Modular Animation System (`include/horizon/Animation/AnimationSystem.hpp`, `src/Animation/AnimationSystem.cpp`)**
   - `Quat` math matching Horizon's `Mat4::fromTRS = T * Rz * Ry * Rx * S` order (normalization, shortest-path SLERP, Euler conversion).
   - `AnimationClip`, `AnimationChannel`, `AnimationInterpolation` (`Step`, `Linear`, `CubicSpline` Hermite), `AnimationPath` (`Translation`, `Rotation`, `Scale`).
   - `AnimationPlayer`: playback, looping, clamping, playback speed, pause/resume, seek, stop, and **crossfade blending** between clips with zero heap allocations inside `advance()`.
   - `SkinData` / `SkinJoint` / `VertexSkinWeight`: joint hierarchy, inverse bind matrices, `computeSkinPalette()`, and portable CPU linear blend skinning (`applyCpuSkinning()`) for OpenGL 3.3 Core.
   - `GltfAnimationLoader`: reads real glTF `animations`, `samplers`, `channels`, and `skins` via `cgltf`. *(Note: all 16 downloaded GLBs in `Game assets/` contain 0 animations and 0 skins, so glTF animation loading was verified against a controlled synthetic animated glTF test fixture.)*
   - `ProceduralAnimation`: frame-rate-independent `spinLocal`, `oscillatePosition`, `pulseScale`, `applyWheelSpin`, `applySteeringAngle`, and `applySuspensionOffset` (explicitly transform-based, not rigid-body vehicle physics).

2. **C# Scripting ABI v3 (`ScriptInterop.hpp`, `ScriptEngine.hpp/.cpp`, `Engine.cpp`, `EngineApi.cs`, `ScriptHost.cs`)**
   - Exposed **`Horizon.Core.Camera`**: `Position`, `Rotation`, `FieldOfView`, `Forward`, `Right`, `ProjectionMode`, `OrthoSize`, `LookAt()`, and smooth exponential chase-camera `FollowTarget()`.
   - Extended **`Horizon.Core.Input`**: `GetMouseButton()`, `MousePosition`, `MouseDelta`, `MouseScroll`, and `GetAxis()` (`"Horizontal"`, `"Vertical"`, `"Mouse X"`, `"Mouse Y"`, `"Mouse ScrollWheel"`).
   - Extended **`Transform` & `Entity`**: `Transform.WorldPosition`, `Entity.Parent` (safe reparenting), `Entity.FindChildByName()`.
   - Added **`Horizon.Core.ProceduralAnim`**: `Lerp`, `MoveTowards`, `LerpAngle`, `SpinLocal`.
   - Zero raw pointers exposed to scripts; all entity handles remain `uint64_t` IDs.
   - Bound `&camera` and live mouse/scroll/button state inside `Engine.cpp`.

3. **Version Updates**
   - `include/horizon/Core/Version.hpp`: `0.37.3`, `kScriptingAbiVersion = 3`
   - `CMakeLists.txt`: `project(HorizonEngine VERSION 0.37.3 ...)`, added `src/Animation/AnimationSystem.cpp` to `HORIZON_CORE_SOURCES`, added `AnimationAndCameraV373Test`

## Build & Test Results

- **Release (`build\release`):** Built cleanly with **0 MSVC `/W4` warnings**.
  - **CTest: 21/21 passed (100%)** in **11.89 sec** (`AnimationAndCameraV373Test`: **0.86 sec**).
- **Debug (`build\development`):** Built cleanly with **0 MSVC `/W4` warnings**.
  - **CTest: 21/21 passed (100%)** in **53.31 sec** (`AnimationAndCameraV373Test`: **1.18 sec**).

### Verified Test Coverage in `AnimationAndCameraV373Test`
1. `Step`, `Linear`, and `CubicSpline` Hermite Vec3 interpolation + `Quat::slerp` halfway rotation.
2. Playback speed `2×`, pause/resume, looping wrap, non-looping clamp, and `crossFadeTo` blending.
3. Skeletal skin palette evaluation + CPU linear blend skinning.
4. Controlled synthetic animated glTF fixture (`Lift` clip + `TestSkin` joint + inverse bind matrix) loaded through `GltfAnimationLoader`.
5. Procedural wheel spin, clamped steering angle, and suspension offset helpers.
6. Live Roslyn-compiled C# script executed in CoreCLR verifying `Input.GetAxis`, `Entity.FindChildByName`, `ProceduralAnim.SpinLocal`, `Camera.FieldOfView`, and `Camera.FollowTarget` with **0 managed exceptions**.
