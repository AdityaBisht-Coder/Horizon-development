# C# Scripting Architecture & `C-ABI v4`

[← Animation System](animation-system.md) · [Docs Index](../index.md) · Next: [Asset Registry v2](asset-registry-v2.md)

## Layered Architecture

1. **Native C++20 Interop (`include/horizon/Scripting/ScriptInterop.hpp`):**
   - Stable C-ABI contract **`kScriptingAbiVersion = 4`** (`include/horizon/Core/Version.hpp:19`).
   - Compile-time `static_assert` layout checks on tightly packed POD structs (`ScriptVec3`, `ScriptFieldInfo`, `ScriptVehicleWheelTelemetry`, `ScriptVehicleTelemetry`).
   - All entity handles use stable `uint64_t` `GameObject` IDs — zero raw C++ pointers or Jolt types cross the boundary.
   - `HorizonNativeApi` callback table covers logging, entity queries/lifecycle, transforms, materials, physics, keyboard/mouse/axis input, camera, time, audio, scene queries, and `vehicle*` telemetry/controls.
2. **CoreCLR Host (`DotNetHost`):**
   - Dynamically loads `hostfxr.dll` / `libhostfxr.so` and binds `[UnmanagedCallersOnly]` entry points in `Horizon.Runtime.dll`.
   - CoreCLR initializes once per OS process; `DotNetHost` safely reuses that host context while script assemblies reload freely.
3. **Managed Runtime Host (`managed/Horizon.Runtime/ScriptHost.cs`):**
   - Loads user `.dll` bytes from memory (`MemoryStream`) inside a **collectible `AssemblyLoadContext`** (`isCollectible: true`) so files on disk never lock.
   - **Validate-Before-Unload hot-reload:** Candidate assembly loads and validates **before** unloading the previous ALC; failed reloads preserve the prior working scripts.
   - Wraps every lifecycle callback in `try/catch`, forwarding exceptions + stack traces to Horizon's `Logger` without crashing C++.
   - Reflects public and `[SerializeField]` fields (`float`, `int`, `bool`, `string`, `Vec3`) for the Inspector and `HORIZON_SCENE 2`.
4. **Managed Public SDK (`managed/Horizon.Core/`):**
   - Pure safe C# (`Horizon.Core.dll`, zero `unsafe` required). See [C# Scripting Workflow & API](../developer-guide/csharp-scripting.md).

## Entity Lifetime Safety

- `World` records deleted entity IDs in `destroyedIds` so destroyed IDs are **never reused**.
- Every native callback verifies `World::isEntityAlive(id)` before touching entity state.
- `ScriptHost.SafeDestroyBehaviour` guarantees `OnDestroy()` runs **at most once** per script instance.

## Compiler Discovery Priority (`ScriptCompiler`)

1. Explicit configured path (`ScriptCompiler::setConfiguredCompilerPath`)
2. Environment variables (`HORIZON_CSC`, then `CSC`)
3. Visual Studio Build Tools / Community / Pro / Enterprise Roslyn `csc.exe` (Windows)
4. Installed `.NET SDK` Roslyn `csc.dll`

## Limitations

- No integrated C# breakpoint debugger inside Horizon Studio (compile with `/debug:portable` PDBs and attach VS Code / Visual Studio / Rider externally).
- Gamepad/joystick polling is not exposed in ABI v4.
