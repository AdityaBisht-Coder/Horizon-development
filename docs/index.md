# Horizon Engine Documentation (`v0.39.2`)

Welcome to the official developer and user documentation for **Horizon Engine (`v0.39.2`)** — a lightweight, open-source (**MIT License**) 3D game engine and desktop editor built with **C++20**, **OpenGL 3.3 Core**, **Jolt Physics `v5.7.0`**, and **.NET 8+ CoreCLR C# scripting (`C-ABI v4`)**.

> **Current Engine Truth (`include/horizon/Core/Version.hpp`, `AssetRegistry.hpp`):**
> - Version: **`0.39.2`**
> - Scene Format: **`HORIZON_SCENE 2`** (v1 backward compatible)
> - Project Format: **`HORIZON_PROJECT 1`**
> - Asset Registry: **`HORIZON_ASSET_REGISTRY 2`** (v1 backward compatible)
> - Scripting ABI: **`kScriptingAbiVersion = 4`**
> - Material Asset: **`HORIZON_MATERIAL 1`** (`.hmat`)

## Status Legend

Throughout these guides, capabilities are tagged explicitly:
- **Implemented:** Available and verified in `v0.39.2`.
- **C++ / Library Only:** Implemented in C++ and tested, but not yet wired into the Editor UI or main `Renderer` draw path.
- **Experimental / Limited:** Available behind an explicit flag/backend or with documented constraints.
- **Planned:** Not yet implemented (see [ROADMAP.md](ROADMAP.md)).

---

## Navigation

### Getting Started
- [System Requirements](getting-started/system-requirements.md) — Hardware, OS, GPU, and `.NET` prerequisites.
- [Installation](getting-started/installation.md) — Windows installer, checksums, upgrades, and uninstalling.
- [Building from Source](getting-started/building-from-source.md) — MSVC x64, CMake/`NMake Makefiles`, Jolt, FMOD, offline `FetchContent`.
- [Your First Project](getting-started/first-project.md) — Launching Horizon Studio, creating a project, running `SkyCollectorCS`, and exporting.

### Horizon Studio Editor Manual
- [Editor Layout & Panels](manual/editor-layout.md) — Palette, splitters, `editor_layout.ini`, and shortcuts.
- [Scenes, Hierarchy & Entities](manual/scenes-and-entities.md) — Scene graph, Inspector, multi-select, and undo/redo.
- [Viewport Navigation & Gizmos](manual/viewport-and-gizmos.md) — Orbit/pan/zoom, ray picking, Move/Rotate/Scale, snapping.
- [Assets, Importing & PBR Materials](manual/assets-and-materials.md) — 3-pane Asset Browser, glTF/GLB, `.hmat` Material Editor, previews.
- [Projects, Runtime & Export](manual/projects-and-export.md) — `.hproj`, standalone runtime, atomic staged `BuildPipeline`.
- [Profiling & Benchmarking](manual/profiling-and-benchmarks.md) — Async `GL_TIME_ELAPSED` timer, Profiler tab, `--run-benchmarks`.

### Engine Architecture
- [Architecture Overview](architecture/overview.md) — Subsystems, `EngineInitStage`, ownership, and frame loop.
- [Rendering Pipeline](architecture/rendering-pipeline.md) — OpenGL 3.3 Core PBR, shadows, instancing, frustum culling, LOD, fog.
- [Physics & Jolt Integration](architecture/physics-and-jolt.md) — Built-in AABB `PhysicsWorld` vs Jolt `v5.7.0` (`--physics jolt`).
- [Audio & FMOD Integration](architecture/audio-and-fmod.md) — 32-voice WaveOut/WMF mixer vs optional FMOD Studio adapter.
- [Animation System](architecture/animation-system.md) — `AnimationPlayer`, glTF clips, CPU skinning, and wiring status.
- [C# Scripting & ABI v4](architecture/scripting-abi-v4.md) — CoreCLR `hostfxr`, collectible ALC, `HorizonNativeApi`, lifetimes.
- [Asset Registry Format v2](architecture/asset-registry-v2.md) — GUIDs, relative paths, `PathResolver`, duplicate detection.
- [Procedural World Generation](architecture/world-generation.md) — `WorldGen` headers, chunk streaming, road network, `MapRegistry`.
- [Vehicle Subsystem Architecture](architecture/vehicle-subsystem.md) — `VehiclePhysics`, `VehicleAnimation`, lighting, audio, VFX, HUD.

### Developer Guide
- [Extending the Engine in C++](developer-guide/cpp-extension.md) — Conventions, `/W4`, adding systems and tests.
- [C# Scripting Workflow & API](developer-guide/csharp-scripting.md) — Complete `Horizon.Core` API reference, hot-reload, debugging.
- [CLI Reference](developer-guide/cli-reference.md) — Every flag verified in `src/main.cpp`.
- [Testing & CTest](developer-guide/testing-and-ctest.md) — All 39 CTest suites and writing regression tests.
- [Release & Packaging Workflow](developer-guide/release-and-packaging.md) — Packaging, Inno Setup 6, checksums, and handbook generation.

### Tutorials
1. [Creating a Simple C# Collectible Game](tutorials/01-collectible-game-cs.md) — Walkthrough based on public `examples/SkyCollectorCS/`.
2. [Importing a GLB Model & Configuring PBR Materials](tutorials/02-glb-and-pbr-materials.md) — Asset Browser import, `.hmat` authoring, and live preview.
3. [Audio Playback & Profiling a Scene](tutorials/03-audio-and-profiling.md) — Built-in tones, `.wav`/`.mp3`, GPU timer ring, and `--run-benchmarks`.

### Reference & Help
- [Troubleshooting](troubleshooting.md) — Verified fixes for setup, OpenGL, `.NET`, C#, assets, and export.
- [Roadmap](ROADMAP.md) — Completed releases through `v0.39.2` and `v0.40.0+` targets.
- [FMOD Licensing Review](audio/FMOD_LICENSING_REVIEW.md) · [FMOD Integration Design](audio/FMOD_INTEGRATION_DESIGN.md) · [Audio Asset Licenses](audio/AUDIO_ASSET_LICENSES.md)
- Root docs: [README.md](../README.md) · [BUILDING.md](../BUILDING.md) · [CONTRIBUTING.md](../CONTRIBUTING.md) · [SECURITY.md](../SECURITY.md) · [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) · [CHANGELOG.md](../CHANGELOG.md)
