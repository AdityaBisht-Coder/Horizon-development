# Horizon Engine C# Scripting SDK (v0.31.0)

Horizon Engine hosts the **real .NET 8+ CoreCLR runtime** dynamically via `hostfxr`, keeping the native C++20 engine core cleanly separated from user game scripts through a stable C-ABI interop table (`HorizonNativeApi`, **`kScriptingAbiVersion = 2`**).

## Architecture

1. **Native C++20 Layer (`include/horizon/Scripting/`)**
   - `ScriptInterop.hpp` — Stable C-ABI contract (`kScriptingAbiVersion = 2`) with compile-time `static_assert` layout checks (`ScriptVec3`, `ScriptFieldInfo`). All entity references use stable `uint64_t` `GameObject` IDs; no raw native engine pointers are exposed to scripts.
   - `DotNetHost` — Dynamically loads `hostfxr.dll` / `libhostfxr.so` and binds `[UnmanagedCallersOnly]` entry points in `Horizon.Runtime.dll`.
   - `ScriptCompiler` — Compiles `.cs` files into `.dll` assemblies with optional portable PDB `/debug:portable`, parses structured compiler diagnostics (`ScriptDiagnostic`), provides 4 script templates (`Behaviour`, `PlayerController`, `TriggerZone`, `Rotator`), and generates `.csproj` files for VS Code / Visual Studio / Rider.
   - `ScriptEngine` — Manages assembly loading/reloading, instance lifetimes, lifecycle dispatch, physics event dispatch, and `[SerializeField]` reflection syncing using an explicit `ScriptCallbackContext` (minimizing scattered static pointers).

2. **Managed SDK (`managed/Horizon.Core/`) — `Horizon.Core.dll`**
   - Pure safe C# API for game developers (no `unsafe` required).
   - Core types: `Vec3`, `KeyCode`, `AudioChannel`, `HitResult`, `SerializeFieldAttribute`, `Entity`, `GameBehaviour`, `Transform`, `Material` (including `Metallic` & `Roughness`), `PhysicsBody`.
   - Static engine APIs: `Input`, `Time`, `Debug`, `Audio` (with `AudioChannel`), `Physics` (`Raycast`), `Scene`.

3. **Managed Runtime Host (`managed/Horizon.Runtime/`) — `Horizon.Runtime.dll`**
   - Loads user script assemblies from bytes inside a **collectible `AssemblyLoadContext`** (`isCollectible: true`) so `.dll` files on disk are never locked and can be safely unloaded/reloaded.
   - Pins the active `EngineBridge` statically to prevent premature GC collection during native callbacks.
   - Wraps every managed lifecycle callback in `try/catch` and forwards exception messages + stack traces to Horizon's native `Logger`.
   - Reflects public and `[SerializeField]` fields (`float`, `int`, `bool`, `string`, `Vec3`) for the Dear ImGui Inspector and `.hscene` v2 serialization.

## Compiler Discovery Priority (`v0.31.0`)

`ScriptCompiler::findCSharpCompiler()` searches in strict order:
1. Explicit user-configured path (`ScriptCompiler::setConfiguredCompilerPath`)
2. Environment variables (`HORIZON_CSC`, then `CSC`)
3. Visual Studio Build Tools / Community / Pro / Enterprise Roslyn `csc.exe` on Windows
4. Installed `.NET SDK` Roslyn `csc.dll`

If none are found, `detectDotNetEnvironment()` returns clear setup guidance instead of failing silently.

## Entity Lifetime Safety (`v0.31.0`)

- `World` records destroyed IDs in a tombstone set (`destroyedIds`) so newly created entities **never reuse a destroyed entity's ID**.
- Every native entity callback in `ScriptEngine` checks `World::isEntityAlive(id)` before touching entity state. Destroyed/invalid entity handles return safe defaults instead of accessing dangling memory.
- `ScriptHost.SafeDestroyBehaviour` tracks a `Destroyed` flag so `OnDestroy()` fires **at most once** per instance.

## Lifecycle Callbacks

Subclass `Horizon.Core.GameBehaviour`:

| Method | When Called |
| --- | --- |
| `Awake()` | Immediately after all scripts on the scene are instantiated |
| `Start()` | After `Awake()` completes on all scripts (safe for `GetComponent<T>()`) |
| `Update(float deltaTime)` | Once per frame while active |
| `FixedUpdate(float fixedDeltaTime)` | Once per fixed physics step |
| `OnCollisionEnter(Entity other)` | On solid physics collision |
| `OnTriggerEnter(Entity other)` | On trigger-volume overlap |
| `OnDestroy()` | Once when script instance is destroyed or assembly unloads |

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

## Atomic Hot-Reloading & Exception Safety

- **No file locking:** Script DLLs are loaded via `MemoryStream`, allowing Roslyn or `dotnet` to overwrite the DLL while Horizon runs.
- **Validate-Before-Unload:** `LoadScriptAssembly` loads and validates the candidate collectible `AssemblyLoadContext` **before** unloading the previous ALC. If a reload fails, the previously working scripts remain active and intact.
- **CoreCLR process lifetime:** CoreCLR itself can only be initialized once per OS process; `DotNetHost` reuses the process-wide host context safely while script assemblies reload freely.
- **Exception isolation:** Exceptions thrown inside any lifecycle callback are caught in `ScriptHost`, counted (`GetExceptionCount()`), stored (`GetLastError()`), and logged to the Console panel without crashing the C++ engine or blocking sibling scripts.
- **Debugging Note:** Horizon Studio does not include a built-in breakpoint debugger; compile with `/debug:portable` PDBs and attach an external debugger (VS Code, Visual Studio, or Rider).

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
powershell -ExecutionPolicy Bypass -File scripts/package_game.ps1 -BuildDir build/release -OutputDir dist/HorizonEngine-v0.31.0
```
