# Horizon Engine C# Scripting SDK (v0.30.0)

Horizon Engine hosts the **real .NET 8+ CoreCLR runtime** dynamically via `hostfxr`, keeping the native C++20 engine core cleanly separated from user game scripts through a stable C-ABI interop table (`HorizonNativeApi`, **`kScriptingAbiVersion = 2`**).

## Architecture

1. **Native C++20 Layer (`include/horizon/Scripting/`)**
   - `ScriptInterop.hpp` — Stable C-ABI contract (`kScriptingAbiVersion = 2`). All entity references use stable `uint64_t` `GameObject` IDs; no raw native engine pointers are exposed to scripts.
   - `DotNetHost` — Dynamically loads `hostfxr.dll` / `libhostfxr.so` and binds `[UnmanagedCallersOnly]` entry points in `Horizon.Runtime.dll`.
   - `ScriptCompiler` — Compiles `.cs` files into `.dll` assemblies using Roslyn `csc.exe` (with optional portable PDB `/debug:portable` for external debugger attach!), detects installed .NET SDK / Runtime with clear install guidance, parses structured compiler diagnostics (`ScriptDiagnostic`), provides 4 script templates (`Behaviour`, `PlayerController`, `TriggerZone`, `Rotator`), and generates `.csproj` files for VS Code / Visual Studio / Rider.
   - `ScriptEngine` — Manages assembly loading/reloading, instance lifetimes, lifecycle dispatch, physics event dispatch, and `[SerializeField]` reflection syncing.

2. **Managed SDK (`managed/Horizon.Core/`) — `Horizon.Core.dll`**
   - Pure safe C# API for game developers (no `unsafe` required).
   - Core types: `Vec3`, `KeyCode`, `AudioChannel`, `HitResult`, `SerializeFieldAttribute`, `Entity`, `GameBehaviour`, `Transform`, `Material` (including `Metallic` & `Roughness`), `PhysicsBody`.
   - Static engine APIs: `Input`, `Time`, `Debug`, `Audio` (with `AudioChannel`), `Physics` (`Raycast`), `Scene`.

3. **Managed Runtime Host (`managed/Horizon.Runtime/`) — `Horizon.Runtime.dll`**
   - Loads user script assemblies from bytes inside a **collectible `AssemblyLoadContext`** (`isCollectible: true`) so `.dll` files on disk are never locked and can be safely unloaded/reloaded.
   - Wraps every managed lifecycle callback in `try/catch` and forwards exception messages + stack traces to Horizon's native `Logger`.
   - Reflects public and `[SerializeField]` fields (`float`, `int`, `bool`, `string`, `Vec3`) for the Dear ImGui Inspector and `.hscene` v2 serialization.

## Lifecycle Callbacks

Subclass `Horizon.Core.GameBehaviour`:

| Method | When Called |
| --- | --- |
| `Awake()` | Immediately after all scripts on the scene are instantiated |
| `Start()` | After `Awake()` completes on all scripts (safe for `GetComponent<T>()`) |
| `Update(float deltaTime)` | Once per frame while active |
| `FixedUpdate(float fixedDeltaTime)` | Once per fixed physics step |
| `OnCollisionEnter(Entity other)` | On solid AABB physics collision |
| `OnTriggerEnter(Entity other)` | On trigger-volume overlap |
| `OnDestroy()` | When script instance is destroyed or assembly unloads |

## Editable Serialized Fields

Mark fields `public` or annotate with `[SerializeField]` (supported types: `float`, `int`, `bool`, `string`, `Vec3`):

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

Fields appear automatically in the Editor **Inspector → C# Scripts**, persist in `HORIZON_SCENE 2` files (`SCRIPT` / `SCRIPT_FIELD`), and are **preserved across hot-reloads**.

## Hot-Reloading & Exception Safety

- **No file locking:** Script DLLs are loaded via `MemoryStream`, allowing Roslyn or `dotnet` to overwrite the DLL while Horizon runs.
- **Collectible ALC:** Reloading calls `OnDestroy()` on active instances, drops references, calls `AssemblyLoadContext.Unload()`, and collects memory before loading the new assembly.
- **CoreCLR process lifetime:** CoreCLR itself can only be initialized once per OS process; `DotNetHost` reuses the process-wide host context safely while script assemblies reload freely.
- **Exception isolation:** Exceptions thrown inside any lifecycle callback are caught in `ScriptHost`, counted (`GetExceptionCount()`), stored (`GetLastError()`), and logged to the Console panel without crashing the C++ engine.

## Scene Serialization (`HORIZON_SCENE 2`)

```
SCRIPT "SkyCollectorCS.CoinSpinner" 1 2
SCRIPT_FIELD "SpinSpeed" float 125
SCRIPT_FIELD "ScoreValue" int 100
```

Scenes without `SCRIPT` lines (and legacy `HORIZON_SCENE 1` files) remain 100% compatible.

## Packaging Standalone Games

Run:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package_game.ps1
```

Outputs a standalone folder containing `Horizon.exe`, `managed/Horizon.Core.dll`, `managed/Horizon.Runtime.dll`, `managed/Horizon.runtimeconfig.json`, `scripts/SkyCollectorCS.Scripts.dll`, and `scenes/sky_collector_cs.hscene`.
