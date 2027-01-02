# Horizon Engine — C++20 API Reference (`v0.39.2`)

Welcome to the Doxygen-generated **C++20 native API reference** for **Horizon Engine v0.39.2**.

This page serves as the dedicated Doxygen main page. Every link to documentation outside the generated HTML output uses canonical GitHub URLs so all local hyperlinks inside `build/docs/cpp/html/` resolve cleanly.

---

## Core Engine Contracts

- **Engine version:** `0.39.2` (`include/horizon/Core/Version.hpp`)
- **C scripting ABI:** `kScriptingAbiVersion = 4` (`include/horizon/Core/Version.hpp`, `include/horizon/Scripting/ScriptInterop.hpp`)
- **Scene format:** `HORIZON_SCENE` version `2` (reads legacy `1` and `2`)
- **Asset registry format:** `HORIZON_ASSET_REGISTRY` version `2` (reads legacy `1` and `2`, `include/horizon/Assets/AssetRegistry.hpp`)
- **Material asset format:** `HORIZON_MATERIAL` version `1` (`.hmat`, `include/horizon/Scene/MaterialAsset.hpp`)
- **Graphics baseline:** OpenGL `3.3 Core`
- **Physics backends:** Built-in `PhysicsWorld` (runtime default) and **Jolt Physics `v5.7.0`** (`HORIZON_ENABLE_JOLT=ON` by default, `--physics jolt`)
- **Audio backends:** Built-in 32-voice WaveOut / Win32 Media Foundation mixer (default) and optional FMOD Studio adapter (`HORIZON_ENABLE_FMOD=OFF`)

---

## Public vs. Internal API Scope

- **Included here:** Public C++20 headers under `include/horizon/` (`81/82` headers carry Doxygen `@file` and type documentation; `include/horizon/Renderer.hpp` is retained as an unmodified baseline header).
- **Excluded from public API:** Private implementations under `src/`, vendored dependencies under `external/` and `third_party/`, and optional proprietary SDKs (e.g. FMOD).
- **Managed C# SDK:** `Horizon.Core` (31 public types, 369 XML-documented members) is generated separately with DocFX (`docfx/docfx.json`).

---

## Companion Documentation (GitHub)

- [Documentation Index (`docs/index.md`)](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/index.md)
- [API Reference Portal (`docs/api/index.md`)](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/api/index.md)
- [Architecture Overview](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/architecture/overview.md)
- [C# Scripting Guide (`Horizon.Core`, ABI v4)](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/developer-guide/csharp-scripting.md)
- [Scripting ABI v4 Architecture](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/architecture/scripting-abi-v4.md)
- [CLI Reference](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/developer-guide/cli-reference.md)
- [Testing & CTest Guide](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/developer-guide/testing-and-ctest.md)
- [Tutorial 1: Building a C# Collectible Game](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/tutorials/01-collectible-game-cs.md)
- [Tutorial 2: GLB Import & PBR Materials](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/tutorials/02-glb-and-pbr-materials.md)
- [Tutorial 3: Audio Playback & Profiling](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs/tutorials/03-audio-and-profiling.md)
- [API Docs CI Workflow](https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/.github/workflows/api-docs.yml)

Use the navigation tree and search bar above to browse namespaces, classes, structs, enumerations, and header files.
