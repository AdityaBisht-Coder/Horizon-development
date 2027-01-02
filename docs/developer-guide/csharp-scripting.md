# C# Scripting Guide (`Horizon.Core`, ABI v4)

Horizon Engine hosts the real **.NET 8+ CoreCLR** runtime dynamically via `hostfxr` and exposes a safe, managed C# API in `Horizon.Core.dll` over a stable C-ABI interop table (**`kScriptingAbiVersion = 4`**). User scripts require no `unsafe` code and never touch raw native pointers or physics-backend types.

> For native hosting, memory layout checks, and `HorizonNativeApi` internals, see [Scripting ABI v4](../architecture/scripting-abi-v4.md).

---

## 1. Prerequisites & Compiler Discovery

- **Runtime (required to run scripts):** x64 **.NET 8.0 Runtime** or newer major version (`net8.0` with `rollForward: LatestMajor` in `managed/Horizon.runtimeconfig.json`).
- **Compiler (required to compile `.cs` scripts into `.dll`):** Visual Studio Build Tools / IDE (Roslyn `csc.exe`) or the .NET 8+ SDK.

`ScriptCompiler::findCSharpCompiler()` (`src/Scripting/ScriptCompiler.cpp`) searches in strict priority order:

1. Explicit configured path (`ScriptCompiler::setConfiguredCompilerPath`)
2. Environment variables: `HORIZON_CSC`, then `CSC`
3. Visual Studio Build Tools / Community / Professional / Enterprise Roslyn `csc.exe` on Windows:
   - `C:/Program Files (x86)/Microsoft Visual Studio/18/BuildTools/MSBuild/Current/Bin/Roslyn/csc.exe`
   - `C:/Program Files/Microsoft Visual Studio/2022/{Community,Professional,Enterprise}/MSBuild/Current/Bin/Roslyn/csc.exe`
   - `C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/MSBuild/Current/Bin/Roslyn/csc.exe`
4. Fallback scan of `C:/Program Files/dotnet/sdk/*/Roslyn/bincore/csc.dll`

> **Known limitation:** `ScriptCompiler::compileScripts()` invokes the discovered compiler path directly (`"<csc>" @"<rsp>"`). On Windows, if discovery falls through to step 4 (`csc.dll`), set `HORIZON_CSC` to a Roslyn `csc.exe` binary or compile your script assembly with `dotnet build`.

---

## 2. Quick Example

```csharp
using Horizon.Core;

namespace GameScripts
{
    public class Rotator : GameBehaviour
    {
        [SerializeField] public float Speed = 90.0f;

        public override void Update(float deltaTime)
        {
            Transform.Rotate(new Vec3(0f, Speed * deltaTime, 0f));
        }
    }
}
```

Fields that are `public` or marked `[SerializeField]` (`float`, `int`, `bool`, `string`, `Vec3`) appear automatically in **Inspector → C# Scripts**, persist in `HORIZON_SCENE 2` files (`SCRIPT` / `SCRIPT_FIELD`), and are **preserved across hot-reloads**.

---

## 3. Lifecycle Callbacks (`GameBehaviour`)

Subclass `Horizon.Core.GameBehaviour`:

| Method | Signature | When Called |
| --- | --- | --- |
| `Awake` | `public virtual void Awake()` | Immediately after scene script instantiation |
| `Start` | `public virtual void Start()` | After `Awake()` finishes on all scripts (safe for `Scene.FindByName` / `GetComponent<T>()`) |
| `Update` | `public virtual void Update(float deltaTime)` | Once per rendered frame while active |
| `FixedUpdate` | `public virtual void FixedUpdate(float fixedDeltaTime)` | Once per fixed physics step |
| `OnCollisionEnter` | `public virtual void OnCollisionEnter(Entity other)` | On solid physics collision |
| `OnTriggerEnter` | `public virtual void OnTriggerEnter(Entity other)` | On trigger-volume overlap |
| `OnDestroy` | `public virtual void OnDestroy()` | At most once when destroyed or unloaded |

`GameBehaviour` also provides: `Entity`, `Transform`, `Name`, `Tag`, `AttachEntity(ulong entityId)`, `GetComponent<T>()`, and `GetComponents<T>()`.

---

## 4. `Horizon.Core` API Reference

All types below live in namespace `Horizon.Core` (`managed/Horizon.Core/{Types,EngineApi,VehicleAnimation}.cs`).

### Core Types (`Types.cs`)

- **`Vec3` (struct):** `X`, `Y`, `Z`, `Vec3(float x, float y, float z)`; static properties `Zero`, `One`, `Up`, `Forward` (`(0,0,-1)`), `Right`; `LengthSquared`, `Length`, `Normalized`; `Dot`, `Cross`, `Lerp`; operators `+`, `-`, unary `-`, `*`, `/`; `ToString()`.
- **`SerializeFieldAttribute`:** `[AttributeUsage(AttributeTargets.Field)]` marks fields for Inspector display and scene serialization.
- **`KeyCode` (enum):** `Space`, `A`–`Z`, `Escape`, `Enter`, `Tab`, `Right`, `Left`, `Down`, `Up`, `F5`, `LeftShift`, `LeftControl`.

### Scene & Entity Types (`EngineApi.cs`)

- **`Entity` (readonly struct, `IEquatable<Entity>`):**
  - Properties: `Id` (`ulong`), `Invalid`, `IsValid`, `Name`, `Tag`, `IsVisible`, `Transform`, `Material`, `Physics`, `Parent`.
  - Methods: `FindChildByName(string childName)`, `GetComponent<T>()`, `GetComponents<T>()`, `Destroy()`.
- **`Transform`:** `Position`, `Rotation`, `Scale`, `WorldPosition`, `Translate(Vec3 delta)`, `Rotate(Vec3 eulerDelta)`.
- **`Material`:** `Color` (`Vec3`), `Metallic` (`float`), `Roughness` (`float`).
- **`PhysicsBody`:** `Velocity` (`Vec3`), `IsGrounded` (`bool`).
- **`HitResult` (struct):** `Entity`, `Distance`, `Point`.
- **`AudioChannel` (enum):** `SFX = 0`, `Music = 1`, `UI = 2`.
- **`CameraProjectionMode` (enum):** `Perspective = 0`, `Orthographic = 1`.
- **`Scene` (static):** `EntityCount`, `FindByName(string)`, `FindByTag(string)`, `FindAllByTag(string)`, `CreateObject(string)`, `DestroyObject(Entity)`.

### Input, Camera, Time, Audio, Physics & Helpers (`EngineApi.cs`)

- **`Input` (static):** `GetKey(KeyCode)`, `GetKeyDown(KeyCode)`, `GetKeyUp(KeyCode)`, `GetMouseButton(int button)`, `MousePosition`, `MouseDelta`, `MouseScroll`, `GetAxis(string axisName)`.
- **`Camera` (static):** `Position`, `Rotation` (`(pitch, yaw, 0)` deg), `FieldOfView`, `Forward`, `Right`, `ProjectionMode`, `OrthoSize`, `LookAt(Vec3 target)`, `FollowTarget(Vec3 targetPos, Vec3 desiredWorldOffset, float lookHeight, float smoothFactor, float deltaTime)`.
- **`ProceduralAnim` (static):** `Lerp(float a, float b, float t)`, `MoveTowards(float current, float target, float maxDelta)`, `LerpAngle(float aDeg, float bDeg, float t)`, `SpinLocal(Entity entity, Vec3 degreesPerSec, float deltaTime)`.
- **`Time` (static):** `DeltaTime`, `FixedDeltaTime`, `ElapsedTime`, `FrameCount`.
- **`Debug` (static):** `Log(object)`, `LogWarning(object)`, `LogError(object)`.
- **`Audio` (static):** `Play(string clipName, float volume = 1.0f)`, `Play(string clipName, float volume, AudioChannel channel)`.
- **`Physics` (static):** `Raycast(Vec3 origin, Vec3 direction, out HitResult hit, float maxDistance = 500f, ulong ignoreEntityId = 0, uint layerMask = 0xFFFFFFFFu)`.

### Vehicle Physics API — ABI v4 (`EngineApi.cs`)

- **`Vehicle` (static):**
  - `Create(Entity entity, string configPath = "")`
  - `Destroy(Entity entity)`
  - `SetInputs(Entity entity, float throttle, float brake, float steer, bool handbrake)`
  - `Reset(Entity entity, Vec3 worldPosition, Vec3 eulerDeg)`
  - `GetTelemetry(Entity entity, out VehicleTelemetryData telemetry)`
  - `SetAutomaticTransmission(Entity entity, bool automatic)`
  - `SetGear(Entity entity, int gearIndex)`
  - `SyncToTransform(Entity entity)`
  - `Step(Entity entity, float deltaTime)`
- **`VehicleTelemetryData` (struct):** `Position`, `EulerDeg`, `LinearVelocity`, `AngularVelocity`, `SpeedMs`, `ForwardSpeedMs`, `SpeedKmh`, `EngineRpm`, `CurrentGear`, `Throttle`, `Brake`, `SteerAngleDeg`, `FixedTimeStep`, `SimulationTime`, `LastStepCpuMs`, `GroundedWheelCount`, `Handbrake`, `CollisionOccurred`, `AutoTransmission`, `WheelFL`, `WheelFR`, `WheelRL`, `WheelRR`.
- **`WheelTelemetryData` (struct):** `Compression`, `SuspensionLength`, `SuspensionForce`, `NormalLoad`, `SteerAngleDeg`, `AngularVelocity`, `SpinAngleDeg`, `SlipRatio`, `SlipAngleDeg`, `LongForce`, `LatForce`, `Grounded`, `IsLocked`, `AbsActive`, `WorldHubPosition`, `ContactPoint`, `ContactNormal`.

### Vehicle Animation Helpers (`VehicleAnimation.cs`)

- **`VehicleIndicatorMode` (enum):** `Off = 0`, `Left = 1`, `Right = 2`, `Hazard = 3`.
- **`VehiclePartMotion` (enum):** `Rotate = 0`, `Translate = 1`.
- **`VehiclePartRig` (struct):** Rest-pose-anchored cached node binding with zero heap allocations during `Update()`. Methods: `Bind(...)`, `Unbind()`, `ResetToRest()`, `UpdateTarget(float rawTarget, float dt)`, `SetDirectAngle(float angleDeg)`; property `IsValid`.
- **`VehicleVisualController : GameBehaviour`:** Ready-made telemetry-driven rig binding steering wheel, 4 wheel steering/spin/suspension pivots, doors, bonnet, boot, pedals, gear lever, and speedometer/tachometer needles. Exposes `[SerializeField]` node names and limits plus `OpenLeftDoor()`, `CloseLeftDoor()`, `OpenRightDoor()`, `CloseRightDoor()`, `OpenBonnet()`, `CloseBonnet()`, `OpenBoot()`, `CloseBoot()`, `SetHeadlights(bool)`, `SetIndicators(VehicleIndicatorMode)`, and `BindParts()`.

---

## 5. Hot-Reload, Lifetime Safety & Debugging

- **Collectible `AssemblyLoadContext`:** Script DLLs are loaded from memory (`MemoryStream`) so files on disk are never locked and can be overwritten while the editor runs.
- **Validate-before-unload:** A candidate assembly is loaded and validated before unloading the previous context. If reload fails, the previously working scripts remain active.
- **Entity lifetime safety:** Destroyed entity IDs are tombstoned in `World`, and native callbacks check `World::isEntityAlive(id)`. `SafeDestroyBehaviour` guarantees `OnDestroy()` fires at most once.
- **Exception isolation:** Exceptions thrown inside managed callbacks are caught, logged to the Console, and prevented from crashing the native C++ engine or blocking sibling scripts.
- **Debugging:** Horizon Studio does not include an embedded breakpoint debugger. Enable portable PDBs (`/debug:portable`) and attach VS Code, Visual Studio, or Rider to the running `Horizon.exe` process.

---

## 6. Scene Serialization Format (`HORIZON_SCENE 2`)

```text
SCRIPT "SkyCollectorCS.CoinSpinner" 1 2
SCRIPT_FIELD "SpinSpeed" float 125
SCRIPT_FIELD "ScoreValue" int 100
```

Scenes without `SCRIPT` lines and legacy `HORIZON_SCENE 1` files remain fully compatible.

---

## Related Guides

- [Tutorial 1: Building a C# Collectible Game](../tutorials/01-collectible-game-cs.md)
- [Scripting ABI v4](../architecture/scripting-abi-v4.md)
- [CLI Reference](cli-reference.md)
- [Troubleshooting](../troubleshooting.md)
