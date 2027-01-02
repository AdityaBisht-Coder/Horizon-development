# Extending Horizon Engine (C++20)

This guide covers conventions for extending Horizon Engine's native C++20 codebase (`v0.39.2`) while keeping module boundaries, ABI contracts, and optional dependencies clean.

> **Version baseline:** C++20 · MSVC `/W4` · OpenGL 3.3 Core · `kScriptingAbiVersion = 4` · `HORIZON_SCENE 2` (v1 readable) · `HORIZON_ASSET_REGISTRY 2` (v1 readable) · `HORIZON_MATERIAL 1`.

---

## 1. Repository Module Map

| Area | Public Headers | Implementation |
| --- | --- | --- |
| Core, Version, Profiler, Benchmarks | `include/horizon/Core/` | `src/Core/` |
| Engine lifecycle & loop | `include/horizon/Engine.hpp` | `src/Engine.cpp`, `src/main.cpp` |
| Platform / Window / Input | `include/horizon/Platform/` | `src/Platform/` |
| Rendering, Shaders, Environment, GPU Timer | `include/horizon/Renderer/` | `src/Renderer/` |
| Scene graph, Components, MaterialAsset, Prefabs | `include/horizon/Scene/` | `src/Scene/` |
| Assets, AssetRegistry v2, OBJ/glTF/Texture loaders | `include/horizon/Assets/` | `src/Assets/` |
| Physics (`PhysicsWorld`, Jolt backend, Vehicles) | `include/horizon/Physics/` | `src/Physics/` |
| Audio (`AudioEngine`, `IAudioBackend`, optional FMOD) | `include/horizon/Audio/` | `src/Audio/` |
| Animation (`AnimationSystem`, `VehicleAnimation`) | `include/horizon/Animation/` | `src/Animation/` |
| C# Scripting (`ScriptInterop`, `DotNetHost`, `ScriptCompiler`, `ScriptEngine`) | `include/horizon/Scripting/` | `src/Scripting/` |
| Editor (Dear ImGui workspace) | `include/horizon/Editor/` | `src/Editor/` |
| Project management & BuildPipeline | `include/horizon/Project/` | `src/Project/` |
| Procedural World Generation | `include/horizon/WorldGen/` | `src/WorldGen/` |

---

## 2. Engine Initialization Stages

`Engine::initialize()` advances through explicit `EngineInitStage` values (`include/horizon/Engine.hpp`), enabling deterministic diagnostics and safe partial cleanup on failure:

1. `Uninitialized` → `Logging` → `Window` → `OpenGLContext` → `Renderer` → `AssetManager` → `AudioEngine` → `PhysicsWorld` → `ScriptEngine` → `SceneSetup` → `Editor` → `FullyInitialized`

When adding a new subsystem, place its initialization after every dependency it requires, log fatal failures clearly, and mirror teardown in reverse order inside shutdown.

---

## 3. Adding a Component or Scene Field

1. **Define the data** in the appropriate header under `include/horizon/Scene/` using plain value types and safe defaults.
2. **Preserve backward compatibility** in `SceneSerializer`:
   - Keep reading existing `HORIZON_SCENE 1` and `HORIZON_SCENE 2` files without error.
   - Use additive tokens or default missing fields instead of breaking existing scene records.
   - Bump `kSceneFormatVersion` in `include/horizon/Core/Version.hpp` only when introducing a format change that older builds cannot safely ignore.
3. **Expose in the Editor Inspector** (`src/Editor/`) with multi-object editing support and grouped undo/redo transactions where applicable.
4. **Update tests** in `tests/` (`SceneSerializerTest`, `SceneStorageTest`, or a focused new test).

---

## 4. Keeping Optional Dependencies Isolated

Horizon Engine isolates heavyweight or proprietary libraries behind abstract interfaces and PIMPL wrappers so public headers remain dependency-free:

- **Jolt Physics (`HORIZON_ENABLE_JOLT`, default `ON`):**
  - Keep Jolt headers out of public `include/horizon/` headers and completely out of C# interop (`ScriptInterop.hpp`).
  - Route runtime dispatch through `PhysicsBackendType` (`Horizon` or `Jolt`) and `isJoltBackendCompiled()` (`include/horizon/Physics/PhysicsBackend.hpp`).
- **FMOD Studio (`HORIZON_ENABLE_FMOD`, default `OFF`):**
  - Never include FMOD headers or vendor proprietary SDK files/binaries into the repository.
  - Access audio backends through `IAudioBackend` (`include/horizon/Audio/AudioBackend.hpp`) and `AudioBackendFactory`.
  - Keep `allowFallbackToBuiltIn = false` unless a caller explicitly requests fallback.

---

## 5. Compiler & Warning Standards

- Build cleanly with **C++20** and **MSVC `/W4`** (zero warnings in new code).
- Prefer RAII ownership and explicit error return values/messages rather than throwing exceptions across module or C-ABI boundaries.
- Do not call OpenGL 4.x-only functions in the core renderer — keep all core passes compatible with **OpenGL 3.3 Core** (including integrated Intel GPUs).
- When using `GL_TIME_ELAPSED` queries, never nest active timers and always poll `GL_QUERY_RESULT_AVAILABLE` asynchronously (see `include/horizon/Renderer/GpuTimer.hpp`).

---

## 6. C-ABI & Format Compatibility Checklist

Before changing any cross-boundary contract, verify all of the following:

| Contract | Source of Truth | Rule |
| --- | --- | --- |
| Engine version | `kVersionString` in `include/horizon/Core/Version.hpp` | Currently `"0.39.2"` |
| Scene format | `kSceneFormatVersion` in `include/horizon/Core/Version.hpp` | Currently `2` (reads `1` & `2`) |
| C scripting ABI | `kScriptingAbiVersion` in `include/horizon/Core/Version.hpp` | Currently `4`; keep `static_assert` layout checks in `ScriptInterop.hpp` |
| Asset registry format | `kAssetRegistryFormatVersion` in `include/horizon/Assets/AssetRegistry.hpp` | Currently `2` (reads `1` & `2`) |
| Material asset format | `kMaterialAssetFormatVersion` in `include/horizon/Scene/MaterialAsset.hpp` | Currently `1` |

When adding a new C-ABI function to `HorizonNativeApi`:
- Update `ScriptInterop.hpp`, `ScriptEngine.cpp`, `managed/Horizon.Runtime/`, and `managed/Horizon.Core/EngineApi.cs` together.
- Never expose raw native pointers or third-party backend structs to C# — pass stable `uint64_t` entity IDs and POD structs.
- Validate entity liveness with `World::isEntityAlive(id)` before mutating state inside native callbacks.

---

## 7. Adding an Automated Test

1. Add a standalone test executable under `tests/` returning `0` on pass and non-zero on failure.
2. Register it in `CMakeLists.txt` using `add_test(NAME <TestName> COMMAND <TargetName>)`.
3. Build the full solution (not only `--target Horizon`) and run `ctest --test-dir build/release --output-on-failure`.
4. See [Testing & CTest](testing-and-ctest.md) for the complete list of all 39 registered suites.

---

## Related Guides

- [Architecture Overview](../architecture/overview.md)
- [Scripting ABI v4](../architecture/scripting-abi-v4.md)
- [C# Scripting Guide](csharp-scripting.md)
- [Testing & CTest](testing-and-ctest.md)
- [Contributing Guidelines](../../CONTRIBUTING.md)
