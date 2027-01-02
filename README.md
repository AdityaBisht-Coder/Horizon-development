<div align="center">

<img src="documentation/assets/horizon_logo.png" alt="Horizon Engine Logo" width="84" />

# Horizon Engine

**Build Beyond Limits.**

A lightweight, modular, free and open-source 3D game engine and desktop editor built with **C++20**, **OpenGL 3.3 Core**, and **.NET 8+ CoreCLR C# scripting** — designed to run smoothly on integrated GPUs and modest hardware.

![Version](https://img.shields.io/badge/version-0.39.2-C59B4E?style=flat-square)
![License](https://img.shields.io/badge/license-MIT-C8C4BC?style=flat-square)
![Platform](https://img.shields.io/badge/platform-Windows%2010%2F11%20x64-1F2126?style=flat-square)
![Graphics](https://img.shields.io/badge/graphics-OpenGL%203.3%20Core-1F2126?style=flat-square)

[Download Installer](#-installation) · [Official Handbook](#-documentation) · [Build from Source](#-build-instructions-windows-powershell) · [License](#-license--product-separation)

</div>

---

## Overview

**Horizon Engine** (`v0.39.2`) pairs a compact native C++20 runtime with **Horizon Studio**, a polished desktop editor styled in Graphite (`#16171A`), Dark Charcoal (`#1F2126`), Antique Brass (`#C59B4E`), and Warm Silver (`#C8C4BC`).

Core principles:
- **Lightweight first:** Runs comfortably on integrated GPUs (tested on Intel Arc 130T) with a compact installer footprint.
- **Open-source core:** Released under the **MIT License** with zero paywalled essential engine features.
- **C++20 + C# workflow:** Native performance in the engine core with managed C# game scripting via CoreCLR (`C-ABI v4`).
- **Honest scope:** Every feature listed below is implemented in the current source tree; planned work is clearly separated in the roadmap.

> **Product Distinction:** **Horizon Engine** is a free, open-source game engine. **Horizon Drive** is a separate, proprietary commercial game built with Horizon Engine. No proprietary Horizon Drive assets, vehicle models, audio recordings, FMOD banks, or commercial game maps are included in this repository or in public engine installers.

---

## Screenshots (Real Horizon Studio Captures)

| Horizon Studio — Populated Scene | PBR Material Editor (`.hmat`) |
| :---: | :---: |
| ![Horizon Studio](documentation/assets/editor_v034_populated.png) | ![Material Editor](documentation/assets/material_editor_v0350.png) |
| **Async GPU Profiler & Benchmarks** | **Embedded GLB Texture Pipeline** |
| ![Profiler](documentation/assets/profiler_v0370.png) | ![GLB Textures](documentation/assets/glb_textured_v0342.png) |

---

## Implemented Features (`v0.39.2`)

- **Rendering (`src/Renderer/`):** OpenGL 3.3 Core PBR renderer, shadow mapping, HDR/exposure controls, soft glow threshold pass, dynamic fog & skybox, GPU instancing, frustum culling, multi-level LOD (`v0.38.0`), and animated water shaders.
- **Scene & ECS (`src/Scene/`):** Hierarchical `GameObject` transforms, `Mesh`/`Material`/`Light`/`AudioSource`/`Collider` components, `HORIZON_SCENE 2` serialization (v1 compatible), undo/redo transactions, and reusable prefabs.
- **Asset Pipeline (`src/Assets/`):** `.obj`, `.gltf`, and `.glb` importing via `cgltf` with embedded PNG/JPEG/BMP/TGA texture extraction, reusable `.hmat` material assets, live FBO material previews, and atomic `AssetRegistry` persistence.
- **Physics (`src/Physics/`):** Built-in rigid-body/AABB collider backend (default at runtime) plus **Jolt Physics v5.7.0** (MIT, compiled ON by default via `HORIZON_ENABLE_JOLT=ON`) providing static mesh shapes, raycasts, and wheeled vehicle dynamics (`--physics jolt`).
- **Audio (`src/Audio/`):** Built-in 32-voice stereo 44.1 kHz software audio mixer (`winmm`) with 3D spatial attenuation/panning and Windows Media Foundation decoding (`.mp3`, `.m4a`, `.aac`, `.wma`, `.flac` alongside PCM `.wav`), plus an optional compile-time **FMOD Studio** adapter (`HORIZON_ENABLE_FMOD=OFF` by default; proprietary FMOD SDK is **not** bundled).
- **C# Scripting (`src/Scripting/`, `managed/`):** Managed CoreCLR hosting (`hostfxr`, .NET 8+) over `C-ABI v4` exposing transforms, input, physics, logging, and vehicle telemetry APIs.
- **Horizon Studio Editor (`src/Editor/`):** Welcome screen, resizable split-pane layout (`editor_layout.ini`), Move/Rotate/Scale viewport gizmos, Hierarchy, Inspector, Asset Browser, Materials tab, Console, Export pipeline, and **About** dialog synchronized to `Version.hpp`.
- **Profiling & Diagnostics (`src/Core/Profiler.hpp`):** Async `GL_TIME_ELAPSED` GPU timer ring, 2×2 real-time FPS/CPU/GPU/RAM graphs, 5 performance presets, and reproducible `--run-benchmarks` CSV/JSON exports.
- **Reliability:** Transactional project opening with rollback on missing/corrupt startup scenes, atomic `.hproj` and layout writes, and duplicate GUID/path guards.

---

## Technology Stack

| Layer | Technology | License |
|---|---|---|
| Core Engine | C++20, CMake 3.20+ | MIT |
| Graphics | OpenGL 3.3 Core, GLAD, GLFW 3.4 | MIT / zlib |
| Editor UI | Dear ImGui `v1.91.9b` | MIT |
| Assets & Images | `cgltf`, `stb_image`, `stb_image_write` | MIT / Public Domain |
| Scripting | C# (.NET 8+ CoreCLR via `hostfxr`, `C-ABI v4`) | MIT |
| Physics | Built-in AABB backend + **Jolt Physics `v5.7.0`** (`HORIZON_ENABLE_JOLT=ON` by default) | MIT |
| Audio | Built-in 32-voice `winmm` mixer + Windows Media Foundation *(optional FMOD adapter OFF)* | MIT / OS |
| Installer | Inno Setup 6 | Inno Setup License |

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [ATTRIBUTIONS.md](ATTRIBUTIONS.md) for complete license details.

---

## System Requirements

| Requirement | Minimum | Recommended |
|---|---|---|
| OS | Windows 10 (64-bit) | Windows 11 (64-bit) |
| CPU | Dual-core x64 processor | Quad-core x64 processor |
| RAM | 4 GB | 8–16 GB |
| GPU | OpenGL 3.3 Core compatible (integrated OK) | Intel Arc / modern integrated or dedicated GPU |
| Disk | ~150 MB free | 1 GB+ for projects & builds |
| Runtime | .NET 8+ Desktop Runtime *(for C# scripting)* | .NET 8/9/10 SDK *(for building scripts)* |

---

## Installation

### Option 1 — Official Windows Installer (Recommended)
1. Download **`HorizonEngine-0.39.2-Setup.exe`** from the [v0.39.2 GitHub Release](https://github.com/AdityaBisht-Coder/Horizon-development/releases/tag/v0.39.2) (or always grab the [latest release](https://github.com/AdityaBisht-Coder/Horizon-development/releases/latest)).
2. Verify the SHA-256 checksum against `checksums-v0.39.2.txt` attached to the release.
3. Run the setup wizard (unsigned local/community build — Windows SmartScreen may show a publisher prompt).
4. Choose **Full** (Editor + `SkyCollectorCS` C# example + PDF Handbook) or **Minimal** (Editor & runtime only).
5. Launch **Horizon Studio** from the Start Menu or optional desktop shortcut.

> The public installer ships the **FMOD-free** MIT build of `Horizon.exe` and contains zero proprietary Horizon Drive assets.

---

## Build Instructions (Windows PowerShell)

### Prerequisites
- Visual Studio 2022+ (or Build Tools) with **Desktop development with C++** (`cl.exe` x64)
- **CMake 3.20+**
- **Git**
- Optional: **.NET 8+ SDK** (to compile C# scripts) and **Inno Setup 6** (to build the installer)

### Build Public Release (No Proprietary SDKs)
Open an **x64 Native Tools Command Prompt for Visual Studio** (or initialize `vcvars64.bat`):

```powershell
git clone https://github.com/AdityaBisht-Coder/Horizon-development.git
cd Horizon-development

# Configure & build Release (Jolt ON by default, FMOD OFF — pure open-source build)
cmake -S . -B build/release_nofmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF
cmake --build build/release_nofmod --target Horizon

# Launch Horizon Studio (add --physics jolt to use Jolt v5.7.0 at runtime)
.\build\release_nofmod\Horizon.exe

# Check version
.\build\release_nofmod\Horizon.exe --version
```

> See [BUILDING.md](BUILDING.md) for offline `FetchContent` paths, `HORIZON_ENABLE_JOLT=OFF`, optional FMOD configuration, and Debug builds.

### Run Automated Tests
```powershell
ctest --test-dir build/release_nofmod --output-on-failure
```

### Build the Public Windows Installer
```powershell
powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1 -OverwriteExisting
```

---

## Repository Structure

```text
ProjectHorizon/
├── include/horizon/          # Public C++20 engine headers
├── src/                      # Engine & Horizon Studio editor implementation
├── managed/                  # Horizon.Core & Horizon.Runtime C# assemblies
├── examples/SkyCollectorCS/  # Open-source C# reference project
├── tests/                    # Automated CTest suites
├── docs/                     # Markdown guides & SDK reference
├── documentation/            # Official PDF Handbook source (build_handbook.py)
├── installer/                # Inno Setup 6 script & branding assets
├── website/                  # Official Vite + React + TypeScript website
├── tools/                    # Installer & utility scripts
├── external/                 # Vendored open-source headers (glad, stb, cgltf)
├── third_party/              # Jolt Physics MIT license notice
├── CMakeLists.txt
├── LICENSE
├── THIRD_PARTY_NOTICES.md
└── ATTRIBUTIONS.md
```

---

## Creating a Project & Running the Example

1. Launch `Horizon.exe` — the **Welcome Screen** appears.
2. Click **New Project**, choose an empty directory, and select a project name.
3. To try the included C# sample game immediately:
   ```powershell
   .\build\release_nofmod\Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
   ```

---

## Documentation

- **Documentation Hub:** [docs/index.md](docs/index.md)
- **Getting Started:** [System Requirements](docs/getting-started/system-requirements.md) · [Installation](docs/getting-started/installation.md) · [Building from Source](docs/getting-started/building-from-source.md) · [First Project](docs/getting-started/first-project.md)
- **Editor Manual:** [Editor Layout](docs/manual/editor-layout.md) · [Scenes & Entities](docs/manual/scenes-and-entities.md) · [Viewport & Gizmos](docs/manual/viewport-and-gizmos.md) · [Assets & Materials](docs/manual/assets-and-materials.md) · [Projects & Export](docs/manual/projects-and-export.md) · [Profiling & Benchmarks](docs/manual/profiling-and-benchmarks.md)
- **Architecture:** [Overview](docs/architecture/overview.md) · [Rendering](docs/architecture/rendering-pipeline.md) · [Physics & Jolt](docs/architecture/physics-and-jolt.md) · [Audio & FMOD](docs/architecture/audio-and-fmod.md) · [Animation](docs/architecture/animation-system.md) · [Scripting ABI v4](docs/architecture/scripting-abi-v4.md) · [Asset Registry v2](docs/architecture/asset-registry-v2.md) · [WorldGen](docs/architecture/world-generation.md) · [Vehicle Subsystem](docs/architecture/vehicle-subsystem.md)
- **Developer Guide:** [C++ Extension](docs/developer-guide/cpp-extension.md) · [C# Scripting](docs/developer-guide/csharp-scripting.md) · [CLI Reference](docs/developer-guide/cli-reference.md) · [Testing & CTest](docs/developer-guide/testing-and-ctest.md) · [Release & Packaging](docs/developer-guide/release-and-packaging.md)
- **Tutorials:** [C# Collectible Game](docs/tutorials/01-collectible-game-cs.md) · [GLB & PBR Materials](docs/tutorials/02-glb-and-pbr-materials.md) · [Audio & Profiling](docs/tutorials/03-audio-and-profiling.md)
- **Troubleshooting & Roadmap:** [Troubleshooting](docs/troubleshooting.md) · [Roadmap](docs/ROADMAP.md) · [Building Guide](BUILDING.md)
- **Official Handbook PDF (58 pages, v0.39.2):** [Download from v0.39.2 Release](https://github.com/AdityaBisht-Coder/Horizon-development/releases/tag/v0.39.2) (`HorizonEngine-Official-Documentation-v0.39.2.pdf`) · [Editable Source](documentation/HANDBOOK_SOURCE.md)

---

## Current Limitations

- **Soft Glow** is a single-pass bright-threshold lift (not multi-pass separable Gaussian bloom).
- **Built-in vs Jolt physics:** Built-in `PhysicsWorld` colliders use axis-aligned AABBs; pass `--physics jolt` (or switch backend in the Editor) to use **Jolt Physics v5.7.0** for rigid-body/mesh/vehicle simulation.
- Dear ImGui uses the non-docking master branch with resizable split panes saved to `editor_layout.ini`.
- No built-in visual 2D Canvas/HUD widget editor or integrated C# breakpoint debugger yet.
- No `.fbx` or `.ogg` decoders yet. Compressed audio (`.mp3`, `.m4a`, `.aac`, `.wma`, `.flac`) uses Windows Media Foundation on Win32 only.
- `AnimationSystem` (`v0.37.3`) implements keyframe playback, glTF animation loading, and CPU skinning (`SkinData`) in C++ and tests, but is **not yet wired into the Editor UI or main `Renderer` draw path**.
- Public Windows installer is currently unsigned (no Authenticode certificate).

---

## Contributing

Contributions to the open-source engine are welcome — see [CONTRIBUTING.md](CONTRIBUTING.md), [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md), and [SECURITY.md](SECURITY.md):
1. Fork the repository and create a feature branch.
2. Build in Release and Debug with MSVC `/W4` (zero warnings) and run `ctest`.
3. Never commit build artifacts, `node_modules/`, caches, proprietary SDK binaries, or private game assets.
4. Open a Pull Request describing your change and verification steps.

---

## License & Product Separation

- **Horizon Engine** and **Horizon Studio** are licensed under the **[MIT License](LICENSE)**.
- Third-party dependencies retain their own open-source licenses; see **[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)**.
- **Horizon Drive** is a **separate proprietary commercial game** and is **not** licensed under MIT or distributed through this repository.
