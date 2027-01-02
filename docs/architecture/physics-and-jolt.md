# Physics Architecture & Jolt Integration

[← Rendering Pipeline](rendering-pipeline.md) · [Docs Index](../index.md) · Next: [Audio & FMOD](audio-and-fmod.md)

## Dual-Backend Design (`PhysicsBackendType`)

Horizon Engine (`v0.39.2`) supports two cleanly separated physics backends selected via CLI (`--physics horizon|jolt`) or the Editor's backend selector (`include/horizon/Physics/PhysicsBackend.hpp`):

| Backend | Enum Value | Compile Flag | Default | Status |
| --- | --- | --- | --- | --- |
| **Horizon Built-in** | `PhysicsBackendType::Horizon` | Always compiled | **Build: Always / Runtime: Default** | **Implemented** |
| **Jolt Physics `v5.7.0`** | `PhysicsBackendType::Jolt` | `HORIZON_ENABLE_JOLT` | **Build: `ON` / Runtime: Opt-in (`--physics jolt`)** | **Implemented (Experimental)** |

Switching backends clears previously registered vehicles to prevent duplicate creation or double simulation. Failures return explicit errors with **zero silent fallback**.

## Built-in Backend (`PhysicsWorld`)

- **Broadphase:** Uniform spatial-hash grid (`setBroadphaseCellSize`, default `4.0`) with sorted packed-key deduplication and fallback list for oversized bodies (`> 64` cells).
- **Body Types:** `Static`, `Dynamic`, `Kinematic`, plus `isTrigger` volumes firing `OnTriggerEnter`.
- **Collider Shapes:** `Box` (**axis-aligned AABB only — no rotated OBB**), `Sphere`, and `Capsule` (cylinder shaft + hemisphere caps) with MTV impulse resolution.
- **Filtering & Queries:** 32-bit `layer`/`mask` filtering, exact shape `raycast()` and `overlapSphere()`, plus Möller–Trumbore `raycastMeshes()` for vehicle suspension rays against visible roads/terrain.
- **Profiling:** Exposes `PhysicsStats` (`totalBodies`, `broadphaseCandidatePairs`, `allPairsBaseline`, `narrowphaseTests`, `collisionsDetected`, `stepTimeMs`).
- **Known Limitations:** No rotated OBB colliders, no angular velocity/torque, and no general hinge/spring constraint solver.

## Jolt Physics `v5.7.0` Integration (`HorizonJolt`)

- Pinned official MIT release (`cf16769bb0ede9c45d57d06068ff0689e9702f5c`, notice in `third_party/JoltPhysics_LICENSE.txt`).
- Isolated inside `src/Physics/Jolt/` (`JoltPhysicsBackend`, `JoltPhysicsWorld`, `JoltVehicle`, `JoltPhysicsAdapter`) — **zero `<Jolt/...>` headers leak into `ScriptEngine.hpp`, public headers, or C#**.
- Provides `MeshShape` BVH static world collision, raycasts, `VehicleConstraint` + `WheeledVehicleController` + `VehicleAntiRollBar` + `OffsetCenterOfMassShape`, multi-surface friction (`SurfaceMaterialType`: `DryAsphalt`, `WetAsphalt`, `Gravel`, `Grass`, `Dirt`), ABS-aware tire impulse callback, and `JPH::DebugRendererSimple` wireframes.
- `v0.39.2` fixes: anti-roll bar stiffness unit normalization (dividing by quarter-vehicle mass), contact-patch force point (`mEnableSuspensionForcePoint = false`), and low-speed longitudinal slip regularization.
