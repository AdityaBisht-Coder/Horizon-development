<div align="center">

<img src="documentation/assets/horizon_logo.png" alt="Horizon Engine emblem" width="84" />

# Horizon Engine

**Going beyond the horizons.**

*by Horizon Interactive*

A free, open-source, MIT-licensed **C++20** game engine and desktop editor (**Horizon Studio**) combining **OpenGL 3.3 Core** PBR rendering, dual physics backends (**Horizon Physics** + **Jolt Physics v5.7.0**), a **32-voice 3D audio mixer**, and **.NET 8+ CoreCLR C# scripting** (`C-ABI v4`).

![Version](https://img.shields.io/badge/version-v0.39.2-C59B4E?style=flat-square&labelColor=151619)
![License](https://img.shields.io/badge/license-MIT-C8C4BC?style=flat-square&labelColor=151619)
![Language](https://img.shields.io/badge/C%2B%2B-20-C59B4E?style=flat-square&labelColor=151619)
![Graphics](https://img.shields.io/badge/OpenGL-3.3%20Core-C8C4BC?style=flat-square&labelColor=151619)
![Platform](https://img.shields.io/badge/platform-Windows%2010%2F11%20x64-98958D?style=flat-square&labelColor=151619)

[Website](https://horizon-development.pages.dev/) · [Releases](https://github.com/AdityaBisht-Coder/Horizon-development/releases/tag/v0.39.2) · [Documentation](docs/index.md) · [Build from Source](#build-instructions) · [Contributing](#contributing)

</div>

---

## Table of Contents

- [Introduction](#introduction)
- [Horizon Studio Screenshots](#horizon-studio-screenshots)
- [Key Capabilities](#key-capabilities)
- [Technical Specifications](#technical-specifications)
- [Architecture Overview](#architecture-overview)
- [Rendering Features](#rendering-features)
- [Physics and Audio Systems](#physics-and-audio-systems)
- [Scripting and Animation](#scripting-and-animation)
- [World Systems](#world-systems)
- [Horizon Studio](#horizon-studio)
- [System Requirements](#system-requirements)
- [Build Instructions](#build-instructions)
- [Quick Start](#quick-start)
- [Documentation](#documentation)
- [Releases](#releases)
- [Current Limitations](#current-limitations)
- [Contributing](#contributing)
- [License](#license)

---

## Introduction

**Horizon Engine (`v0.39.2`)** is built by **Horizon Interactive** with a simple goal: deliver a capable, readable, extensible 3D game engine and real desktop editor without multi-gigabyte downloads, paid seats, or high-end GPU requirements.

Core principles:
- **Lightweight native core:** Compact C++20 runtime with fast startup on integrated GPUs (validated on Intel Arc 130T).
- **Open-source foundation:** Released under the **MIT License** with zero paywalled essential engine features.
- **Explicit architecture:** `Engine` owns subsystems directly by value with deterministic `EngineInitStage` startup and reverse-order teardown.
- **Honest scope:** Every feature below is verified in the current repository; library-only modules and unscheduled roadmap items are labeled explicitly.

> **Product Separation:** **Horizon Engine** and **Horizon Studio** are free, open-source software under the MIT License. **Horizon Drive** is a separate, proprietary commercial game built using Horizon Engine. No proprietary Horizon Drive assets, vehicle models, audio recordings, FMOD banks, or commercial game maps are included in this repository or its public installers.

---

## Horizon Studio Screenshots

All captures below are genuine screenshots of **Horizon Studio** tracked inside this repository.

| Populated Scene & Asset Browser | PBR Material Editor (`.hmat`) |
| :---: | :---: |
| ![Horizon Studio populated scene](documentation/assets/editor_v034_populated.png) | ![PBR Material Editor with live FBO preview](documentation/assets/material_editor_v0350.png) |
| **Async GPU Profiler & Benchmarks** | **Embedded GLB Texture Pipeline (`cgltf`)** |
| ![Async GPU Profiler telemetry](documentation/assets/profiler_v0370.png) | ![Embedded textured GLB model in viewport](documentation/assets/glb_textured_v0342.png) |

---

## Key Capabilities

| Area | Status in `v0.39.2` | Summary |
| --- | --- | --- |
| **Rendering (`src/Renderer/`)** | Implemented | OpenGL 3.3 Core PBR, HDR `.hdr` skyboxes, atmospheric fog, GPU instancing, frustum culling, multi-level LOD, PCF 3×3 directional shadows |
| **Assets & Materials (`src/Assets/`, `src/Scene/`)** | Implemented | `.obj`/`.gltf`/`.glb` (`cgltf`), PNG/JPG/BMP/TGA/PPM/`.hdr`, `.hmat` PBR materials with live FBO previews, `HORIZON_ASSET_REGISTRY 2` |
| **Horizon Studio (`src/Editor/`)** | Implemented | Resizable split panes, Hierarchy parenting, mixed-value Inspector, Möller–Trumbore ray picking, Move/Rotate/Scale gizmos, undo/redo |
| **Physics (`src/Physics/`)** | Implemented | Built-in spatial-hash AABB/Sphere/Capsule backend (default) + pinned **Jolt Physics `v5.7.0`** (`--physics jolt`, `HORIZON_ENABLE_JOLT=ON`) |
| **Audio (`src/Audio/`)** | Implemented | 32-voice 44.1 kHz stereo WaveOut 3D mixer + Windows Media Foundation decoding; optional compile-time FMOD adapter (`OFF` by default) |
| **C# Scripting (`src/Scripting/`, `managed/`)** | Implemented | Dynamic .NET 8+ CoreCLR host (`hostfxr`) over `C-ABI v4` with validate-before-unload hot-reload |
| **Profiling (`src/Core/`)** | Implemented | Async `GL_TIME_ELAPSED` query ring (`GpuTimerRing`), 2×2 real-time graphs, 5 performance presets, `--run-benchmarks` CSV/JSON export |
| **Vehicle Physics (`src/Physics/VehiclePhysics/`)** | Implemented | 120 Hz fixed-step vehicle dynamics, `.hveh` configs, tire/suspension/ARB tuning, and telemetry exposed through `C-ABI v4` |
| **Animation (`src/Animation/`)** | C++ Library | `AnimationSystem`, `GltfAnimationLoader`, `SkinData` CPU skinning, and `ProceduralAnimation` (not yet wired into Editor UI / Renderer) |
| **WorldGen (`src/WorldGen/`)** | C++ Library | Deterministic chunk streaming, biome/noise sampling, road networks, and `.hmap` `MapRegistry` for custom runners and CTest |

---

## Technical Specifications

| Specification | Value |
| --- | --- |
| **Current Version** | `v0.39.2` (`include/horizon/Core/Version.hpp`) |
| **Core Language** | C++20 (`CMake 3.20+`, MSVC `/W4`) |
| **Graphics API** | OpenGL 3.3 Core (`GLAD`, `GLFW 3.4`) |
| **Editor UI** | Dear ImGui `v1.91.9b` (non-docking master, persistent split panes) |
| **Asset & Image Loaders** | `cgltf`, `stb_image`, `stb_image_write` (vendored in `external/`) |
| **Scripting Runtime** | C# on .NET 8+ CoreCLR (`hostfxr`, `kScriptingAbiVersion = 4`) |
| **Physics Backends** | Built-in `PhysicsWorld` (default) + **Jolt Physics `v5.7.0`** (MIT, `ON` by default) |
| **Audio Backends** | Built-in 32-voice WaveOut mixer + WMF (default) + optional FMOD adapter (`OFF`) |
| **File Formats** | `HORIZON_PROJECT 1` (`.hproj`), `HORIZON_SCENE 2`, `HORIZON_MATERIAL 1` (`.hmat`), `HORIZON_ASSET_REGISTRY 2` (`.hreg`), `HORIZON_VEHICLE 1` (`.hveh`) |
| **Automated Tests** | 39 CTest targets registered in `CMakeLists.txt` |
| **License** | MIT (`LICENSE`, notices in `THIRD_PARTY_NOTICES.md`) |

---

## Architecture Overview

`Engine` (`include/horizon/Engine.hpp`) owns core subsystems explicitly by value and progresses deterministically through `EngineInitStage`:

```text
Uninitialized → WindowReady → GladReady → InputReady → AudioReady
              → ScriptingReady → ImGuiContextReady → ImGuiGlfwReady
              → ImGuiGl3Ready → RendererReady → ViewportFboReady → FullyInitialized
```

```text
  src/main.cpp (CLI: --project, --game, --scene, --physics, --run-benchmarks)
        │
        ▼
      Engine ──► Window (GLFW 3.4) + GLAD (OpenGL 3.3 Core) + Input
        ├──► AssetManager ──► AssetRegistry v2 (.hreg) + ObjLoader + GltfLoader + TextureLoader
        ├──► World ──► GameObject[] + InstancedGroup[] + SceneLightingSettings
        ├──► PhysicsWorld (+ isolated HorizonJolt PIMPL in ScriptEngine)
        ├──► AudioEngine (32-voice WaveOut/WMF) / optional FmodAudioBackend
        ├──► ScriptEngine ──► DotNetHost (hostfxr) ──► Horizon.Runtime.dll ──► Horizon.Core.dll
        ├──► Renderer ──► Offscreen Viewport FBO + GpuTimerRing
        └──► Editor (Dear ImGui v1.91.9b) + EditorHistory + ViewportInteraction
```

See [docs/architecture/overview.md](docs/architecture/overview.md) for full subsystem ownership and frame-loop details.

---

## Rendering Features

- **PBR Shading:** Cook-Torrance GGX metallic/roughness/AO pipeline with screen-space `dFdx`/`dFdy` normal mapping, emissive and occlusion maps, `alphaMode` (`OPAQUE`/`MASK`/`BLEND` with cutout shadows), double-sided culling control, and `KHR_materials_pbrSpecularGlossiness` import conversion.
- **Reusable `.hmat` Material Assets:** `HORIZON_MATERIAL 1` files with live isolated OpenGL FBO preview (`Sphere`/`Cube`/`Plane`), shared scene propagation, and synchronized `MaterialUndoPatch` undo/redo.
- **Environment & Atmosphere:** Radiance `.hdr` equirectangular skybox decoding with ACES filmic tone mapping, roughness/Fresnel environment reflections, and `FogSettings` (`None`/`Linear`/`Exp`/`Exp2` with height falloff and horizon blend).
- **Large-Scene Efficiency:** GPU `InstancedGroup` rendering (shadow + main passes), Gribb–Hartmann 6-plane frustum culling with Arvo oriented AABBs, and multi-level `LODGroup` selection with hysteresis and optional material overrides.
- **Shadows & Lighting:** Texel-snapped directional depth shadow map (`1024px` Medium / `2048px` High) with 3×3 PCF filtering and up to 8 active point lights (`RenderStats::droppedPointLights` reports excess).

---

## Physics and Audio Systems

### Dual Physics Backends
- **Horizon Physics (runtime default):** Uniform spatial-hash broadphase, Box (AABB), Sphere, and Capsule colliders, triggers, 32-bit layer masks, `raycast()`, `raycastMeshes()`, and `overlapSphere()`.
- **Jolt Physics `v5.7.0` (`HORIZON_ENABLE_JOLT=ON` by default, MIT License):** Integrated behind an isolated PIMPL adapter (`HorizonJolt`) with zero `<Jolt/...>` header leaks into public engine headers. Selectable via `--physics jolt` or inside Horizon Studio for BVH triangle `MeshShape` road/terrain collision, multi-surface friction, active-edge seam stability, and 120 Hz wheeled vehicle dynamics.

### Hybrid Audio Architecture
- **Built-in 32-voice Mixer (default):** Stereo 44.1 kHz WaveOut (`winmm`) software mixer with independent SFX/Music/UI channels, looping, pitch resampling (`0.1×–4.0×`), voice stealing, `tanh` soft limiting, and 3D spatial attenuation/panning. Supports PCM `.wav` plus `.mp3`, `.m4a`, `.aac`, `.wma`, and `.flac` via Windows Media Foundation on Win32.
- **Optional FMOD Studio Adapter:** Compiles only with `-DHORIZON_ENABLE_FMOD=ON` and a user-supplied `-DHORIZON_FMOD_SDK_ROOT`. Proprietary FMOD binaries are **never** bundled or downloaded.

---

## Scripting and Animation

### C# Scripting (`C-ABI v4`)
- Dynamically hosts `.NET 8+` CoreCLR (`.NET 9/10` compatible) via `hostfxr` with stable `uint64_t` tombstone-protected entity IDs.
- Exposes `GameBehaviour` lifecycle callbacks, `Transform`, `Material`, `Physics.Raycast`, `Camera`, mouse/axis `Input`, `Audio`, `Scene` queries, and `Vehicle` telemetry APIs through `Horizon.Core.dll`.
- Uses **validate-before-unload hot-reload**: candidate DLLs load from `MemoryStream` into a collectible `AssemblyLoadContext` before replacing live scripts, preserving `[SerializeField]` values.

### Animation System (`src/Animation/`)
- `AnimationSystem` provides `Quat` math, `Step`/`Linear`/`CubicSpline` Hermite interpolation, `AnimationPlayer` (loop, speed, pause, seek, crossfade), `SkinData` CPU skinning, `GltfAnimationLoader`, and `ProceduralAnimation` helpers.
- Verified in C++ and CTest (`AnimationAndCameraV373Test`), **not yet wired** into the core Horizon Studio UI or main `Renderer` draw path.

---

## World Systems

- **`src/WorldGen/` (11 headers):** Modular C++ subsystem implementing deterministic chunk-streamed open-world generation, biome/noise sampling, road network topology, and `MapRegistry` (`.hmap`) loading.
- **`src/Vehicle/`, `src/VFX/`, `src/UI/`:** Reusable C++ modules for articulated vehicle rigs, lighting controllers, physics-driven smoke/skid effects, and telemetry HUDs tested via CTest and custom runners.

---

## Horizon Studio

Horizon Studio is the unified desktop editor bundled in `Horizon.exe`:
- **Persistent Workspace:** Resizable 5 px split panes persisted to `editor_layout.ini` (`HORIZON_LAYOUT 1`) styled in Graphite (`#151619`), Panel Charcoal (`#1C1E23`), Antique Brass (`#C59B4E`), and Warm Silver (`#C8C4BC`).
- **Scene Authoring:** Recursive Hierarchy tree with drag-and-drop parenting, multi-object mixed-value Inspector, Möller–Trumbore ray picking, Move/Rotate/Scale gizmos, Local/Global toggle, and snapping.
- **Asset Browser & Materials Tab:** Thumbnail previews, relative-path migration, duplicate GUID guards, and live `.hmat` FBO previews.
- **Reliability:** Transactional project opening (`openProjectTransactional()`), atomic `.hproj`/scene/layout writes, pre-edit undo/redo transactions (with `MaterialUndoPatch`), and profile-aware staged Windows exports.
- **Built-in Profiler:** Live FPS, CPU frame time, async GPU pass timings (`Shadow` / `Main`), draw calls, RAM usage, and `--run-benchmarks` CSV/JSON export.

---

## System Requirements

| Requirement | Minimum | Recommended |
| --- | --- | --- |
| **OS** | Windows 10 (64-bit x64) | Windows 11 (64-bit x64) |
| **CPU** | Dual-core x64 | Quad-core x64 |
| **RAM** | 4 GB | 8–16 GB |
| **GPU** | OpenGL 3.3 Core compatible (integrated OK) | Intel Arc / modern integrated or dedicated GPU |
| **Disk** | ~150 MB free | 1 GB+ for projects & builds |
| **Runtime** | .NET 8.0+ x64 Runtime *(for C# scripting)* | .NET 8/9/10 SDK *(for compiling scripts)* |

---

## Build Instructions

### Prerequisites
- Visual Studio 2022 or newer (or Build Tools) with **Desktop development with C++** (MSVC C++20)
- **CMake 3.20+** and **Git**
- Optional: **.NET 8+ SDK** (to compile C# assemblies and `SkyCollectorCS`) and **Inno Setup 6** (to build the Windows installer)

### Configure & Build (Public MIT Release — FMOD OFF, Jolt ON)

Open an **x64 Native Tools Command Prompt for Visual Studio** (or initialize `vcvars64.bat`):

```powershell
git clone https://github.com/AdityaBisht-Coder/Horizon-development.git
cd Horizon-development

# Configure & build Release (pure open-source build; Jolt v5.7.0 ON, FMOD OFF)
cmake -S . -B build/release_nofmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF -DHORIZON_ENABLE_JOLT=ON
cmake --build build/release_nofmod --target Horizon

# Launch Horizon Studio (add --physics jolt to activate Jolt v5.7.0 at runtime)
.\build\release_nofmod\Horizon.exe

# Check version
.\build\release_nofmod\Horizon.exe --version
```

`CMake` fetches GLFW `3.4`, Dear ImGui `v1.91.9b`, and Jolt Physics `v5.7.0` automatically. See [BUILDING.md](BUILDING.md) for offline `FetchContent` overrides, `-DHORIZON_ENABLE_JOLT=OFF`, Debug builds, and optional FMOD SDK configuration.

### Run Automated Tests

```powershell
ctest --test-dir build/release_nofmod --output-on-failure
```

---

## Quick Start

1. Launch `Horizon.exe` (via installer or `build/release_nofmod/Horizon.exe`).
2. Create a new project from the **File → New Project** workflow (choose a folder outside `Program Files`).
3. To try the included C# collectible sample immediately:

```powershell
.\build\release_nofmod\Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
```

Other verified CLI flags:

```powershell
Horizon.exe --project "examples\SkyCollectorCS\SkyCollectorCS.hproj"
Horizon.exe --scene "examples\FirstPlayable\sky_collector.hscene"
Horizon.exe --physics jolt
Horizon.exe --run-benchmarks "out\benchmarks\v0.39.2"
```

---

## Documentation

- **Documentation Hub:** [docs/index.md](docs/index.md)
- **Official Technical Handbook (58 pages, `v0.39.2`):** [Download PDF from v0.39.2 Release](https://github.com/AdityaBisht-Coder/Horizon-development/releases/download/v0.39.2/HorizonEngine-Official-Documentation-v0.39.2.pdf) · [Editable Source](documentation/HANDBOOK_SOURCE.md)
- **Getting Started:** [System Requirements](docs/getting-started/system-requirements.md) · [Installation](docs/getting-started/installation.md) · [Building from Source](docs/getting-started/building-from-source.md) · [First Project](docs/getting-started/first-project.md)
- **Editor Manual:** [Editor Layout](docs/manual/editor-layout.md) · [Scenes & Entities](docs/manual/scenes-and-entities.md) · [Viewport & Gizmos](docs/manual/viewport-and-gizmos.md) · [Assets & Materials](docs/manual/assets-and-materials.md) · [Projects & Export](docs/manual/projects-and-export.md) · [Profiling & Benchmarks](docs/manual/profiling-and-benchmarks.md)
- **Architecture:** [Overview](docs/architecture/overview.md) · [Rendering](docs/architecture/rendering-pipeline.md) · [Physics & Jolt](docs/architecture/physics-and-jolt.md) · [Audio & FMOD](docs/architecture/audio-and-fmod.md) · [Animation](docs/architecture/animation-system.md) · [Scripting ABI v4](docs/architecture/scripting-abi-v4.md) · [Asset Registry v2](docs/architecture/asset-registry-v2.md) · [WorldGen](docs/architecture/world-generation.md) · [Vehicle Subsystem](docs/architecture/vehicle-subsystem.md)
- **Developer Guide & APIs:** [API Reference Portal](docs/api/index.md) · [C++ Extension](docs/developer-guide/cpp-extension.md) · [C# Scripting](docs/developer-guide/csharp-scripting.md) · [CLI Reference](docs/developer-guide/cli-reference.md) · [Testing & CTest](docs/developer-guide/testing-and-ctest.md) · [Release & Packaging](docs/developer-guide/release-and-packaging.md)
- **Tutorials:** [C# Collectible Game](docs/tutorials/01-collectible-game-cs.md) · [GLB & PBR Materials](docs/tutorials/02-glb-and-pbr-materials.md) · [Audio & Profiling](docs/tutorials/03-audio-and-profiling.md)
- **More:** [Troubleshooting](docs/troubleshooting.md) · [Roadmap](docs/ROADMAP.md) · [Changelog](CHANGELOG.md) · [Website](https://horizon-development.pages.dev/)

---

## Releases

- **Latest Stable Release (`v0.39.2`):** [GitHub Release Page](https://github.com/AdityaBisht-Coder/Horizon-development/releases/tag/v0.39.2)
  - Windows Installer: [`HorizonEngine-0.39.2-Setup.exe`](https://github.com/AdityaBisht-Coder/Horizon-development/releases/download/v0.39.2/HorizonEngine-0.39.2-Setup.exe) (`3.38 MB`, FMOD-free, Jolt `v5.7.0` ON)
  - PDF Handbook: [`HorizonEngine-Official-Documentation-v0.39.2.pdf`](https://github.com/AdityaBisht-Coder/Horizon-development/releases/download/v0.39.2/HorizonEngine-Official-Documentation-v0.39.2.pdf) (58 pages)
  - SHA-256 Checksums: [`checksums-v0.39.2.txt`](https://github.com/AdityaBisht-Coder/Horizon-development/releases/download/v0.39.2/checksums-v0.39.2.txt)
- **All Releases:** [GitHub Releases](https://github.com/AdityaBisht-Coder/Horizon-development/releases)

> Note: Public Windows installers are currently unsigned (no Authenticode certificate). Always verify the SHA-256 checksum or compile from source.

---

## Current Limitations

- **Soft Glow** is a single-pass bright-threshold lift (no multi-pass separable Gaussian bloom, SSAO, or SSR in the core `Renderer` yet).
- **Shadows** use a single texel-snapped directional depth map (`1024px`/`2048px` PCF 3×3); cascaded shadow maps are not yet wired into the core `Renderer`.
- **Built-in vs. Jolt:** Built-in `PhysicsWorld` box colliders use axis-aligned AABBs; pass `--physics jolt` or switch in Horizon Studio for Jolt `v5.7.0` `MeshShape`/rigid-body simulation.
- **Animation:** `AnimationSystem` (`v0.37.3`) is implemented and tested in C++, but not yet wired into the Horizon Studio UI or main `Renderer` draw path.
- **UI & Tooling:** Dear ImGui uses the non-docking master branch with persistent split panes; no visual 2D HUD layout editor or integrated C# breakpoint debugger yet.
- **Formats:** No `.fbx`, `.exr`, or `.ogg` decoders yet. Compressed audio uses Windows Media Foundation on Win32 only.
- **Platform:** Primary verified target is Windows 10/11 x64; public installers are unsigned.

---

## Contributing

Contributions to the open-source engine are welcome. Please review [CONTRIBUTING.md](CONTRIBUTING.md), [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md), and [SECURITY.md](SECURITY.md), and report bugs or proposals via [GitHub Issues](https://github.com/AdityaBisht-Coder/Horizon-development/issues).

1. Fork the repository and create a feature branch.
2. Build in Release/Debug with MSVC `/W4` and run `ctest`.
3. Never commit build artifacts, `node_modules/`, caches, proprietary SDK binaries, or private game assets.
4. Open a pull request describing your change and verification steps.

---

## License

- **Horizon Engine** and **Horizon Studio** are licensed under the **[MIT License](LICENSE)** by Horizon Engine contributors (**Horizon Interactive**).
- Third-party open-source dependencies retain their own licenses — see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [ATTRIBUTIONS.md](ATTRIBUTIONS.md).
- **Horizon Drive** is a separate proprietary commercial game and is **not** licensed under MIT or distributed through this repository.
