# Vehicle Subsystem Architecture

[← Procedural World Generation](world-generation.md) · [Docs Index](../index.md) · Next: [C++ Extension Guide](../developer-guide/cpp-extension.md)

## Status in `v0.39.2`

**Implemented (Reusable C++ Engine Libraries & C# `C-ABI v4`)** — Verified by `VehiclePhysicsV390Test`, `JoltPhysicsTest`, `JoltRuntimeTest`, `JoltTractionTest`, `JoltSuspensionDynamicsTest`, `VehicleAnimationTest`, `VehicleLightingTest`, `VehicleAudioTest`, `VehicleVfxTest`, `VehicleHudTest`, and `Phase11AudioAndPhysicsTest`. *(No proprietary commercial game assets, vehicle models, or audio recordings are included in this repository.)*

## Module Breakdown

| Layer | Headers | Purpose |
| --- | --- | --- |
| **Built-in Vehicle Physics** | `include/horizon/Physics/VehiclePhysics/{VehicleConfig,VehicleBody,VehicleWheel,VehicleSuspension,VehicleTire,VehicleDrivetrain,VehiclePhysics}.hpp` | 120 Hz fixed-timestep 6-DOF vehicle simulation: spring-damper suspension with bump/rebound & anti-roll bars, simplified Pacejka Magic Formula tire with friction ellipse, RPM→Nm torque curve, `FWD`/`RWD`/`AWD`, auto/manual shifting, ABS-ready braking, and debug lines. |
| **Jolt Vehicle Backend** | `src/Physics/Jolt/JoltVehicle.cpp` | Dispatched transparently via `ScriptEngine` when `--physics jolt` is active (`VehicleConstraint` + `WheeledVehicleController` + multi-surface friction). Zero Jolt types leak to C#. |
| **C# `Vehicle` API (ABI v4)** | `include/horizon/Scripting/ScriptInterop.hpp`, `managed/Horizon.Core/EngineApi.cs` | Safe managed `Vehicle` API + `VehicleTelemetryData` / `WheelTelemetryData` PODs (`ScriptVehicleTelemetry`, `static_assert` guarded). |
| **Animation & Lighting** | `include/horizon/Animation/{VehicleAnimation,VehicleLighting}.hpp`, `managed/Horizon.Core/VehicleAnimation.cs` | Vehicle-independent node-binding rig for steering, wheels, suspension, doors/bonnet/boot, needles, and manual/automatic lamps (headlights, high beam, brake, reverse, indicators, hazards). |
| **Audio** | `include/horizon/Audio/VehicleAudio.hpp` | Telemetry-driven vehicle sound controller targeting either `BuiltInAudioBackend` or optional `FmodAudioBackend`. |
| **Camera, VFX & HUD** | `Camera/VehicleCameraController.hpp`, `VFX/{VehicleVFX,VehicleVfxRenderer}.hpp`, `UI/VehicleHUD.hpp`, `Vehicle/VehicleAssetConfig.hpp` | Chase/Free/Interior cameras, physics-driven smoke/skids/dust/brake-glow/exhaust VFX, and classic analog telemetry HUD renderer. |

See [Physics & Jolt Integration](physics-and-jolt.md) and [C# Scripting & ABI v4](scripting-abi-v4.md) for backend isolation rules.
