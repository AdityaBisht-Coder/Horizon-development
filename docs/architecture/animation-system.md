# Animation System Architecture

[← Audio & FMOD](audio-and-fmod.md) · [Docs Index](../index.md) · Next: [C# Scripting & ABI v4](scripting-abi-v4.md)

## Implementation Status (Important Distinction)

| Component | Header | Status in `v0.39.2` |
| --- | --- | --- |
| `Quat`, `AnimationClip`, `AnimationChannel`, `AnimationPlayer` | `include/horizon/Animation/AnimationSystem.hpp` | **C++ / Library Only** (tested in `AnimationAndCameraV373Test`; **not yet wired into Editor UI or main `Renderer`**) |
| `SkinData`, `VertexSkinWeight`, CPU skinning | `include/horizon/Animation/AnimationSystem.hpp` | **C++ / Library Only** (no GPU skinning shader in main `Renderer` yet) |
| `GltfAnimationLoader` | `include/horizon/Animation/AnimationSystem.hpp` | **C++ / Library Only** (`Step`, `Linear`, `CubicSpline` Hermite interpolation) |
| `ProceduralAnimation` (C++) & `ProceduralAnim` (C# ABI v3+) | `AnimationSystem.hpp`, `managed/Horizon.Core/EngineApi.cs` | **Implemented** |
| `VehicleAnimationController` & `VehicleVisualController` | `VehicleAnimation.hpp`, `managed/Horizon.Core/VehicleAnimation.cs` | **Implemented (C++ / C# library & custom runners)** |
| `VehicleLightingController` | `include/horizon/Animation/VehicleLighting.hpp` | **Implemented (C++ library & custom runners)** |

## Core `AnimationSystem` Types (`v0.37.3`)

- **`Quat`:** `normalized()`, `slerp()`, `fromEulerDeg()`, `toEulerDeg()`, `toMatrix()`.
- **`AnimationInterpolation`:** `Step`, `Linear`, `CubicSpline`.
- **`AnimationPath`:** `Translation`, `Rotation`, `Scale`.
- **`AnimationPlayer`:** Evaluates clips with looping, playback speed, pause/resume, seek, and crossfade blending — zero heap allocations inside `update()` when target buffers are pre-reserved.
- **`SkinData` / `SkinJoint`:** Joint hierarchy, `inverseBindMatrix`, bind pose TRS, and 4-bone `VertexSkinWeight` CPU skinning.

## Vehicle Animation & Lighting

Reusable, vehicle-independent controllers binding GLB hierarchy node names to motion modes (steering wheel, front-wheel steer, wheel spin, suspension travel, opening doors/bonnet/boot, pedals, needles) and lamp states (headlights, high beam, brake lights, reverse lights, left/right indicators, hazards). Exposed to C# via `VehicleVisualController` in `managed/Horizon.Core/VehicleAnimation.cs`.

## Planned Integration Work

Wiring `AnimationPlayer` and CPU skinning cleanly into the Horizon Studio Inspector, Timeline/Playback controls, and `Renderer` vertex upload pipeline is deferred to a future release (see [ROADMAP.md](../ROADMAP.md)).
