# Horizon Engine

**Horizon Engine** is a lightweight, modular 3D game engine built with **C++20**, **OpenGL 3.3 Core**, **GLFW 3.4**, **Dear ImGui**, and **genuine .NET 8+ CoreCLR C# scripting**.

<details open>
<summary><strong>Project snapshot</strong></summary>

- **Current version:** 0.30.0
- **Identity:** Graphite · Dark Charcoal · Antique Brass · Warm Silver
- **Native Core:** C++20 · OpenGL 3.3 Core · GLFW 3.4 · Dear ImGui 1.91.9b
- **Scripting:** C# (.NET 8+ CoreCLR via `hostfxr`, C-ABI v2)
- **Scene / Project Formats:** `HORIZON_SCENE 2` (v1 compatible) · `HORIZON_PROJECT 1` · `.hprefab`
- **Automated Tests:** 11 CTest suites
- **Distribution:** `dist/HorizonEngine-v0.30.0/`

</details>

## Core Features (v0.30.0)

- **Horizon Studio Editor (`v0.26.0`):** Graphite/Charcoal/Antique Brass/Warm Silver theme, menu bar, toolbar, Hierarchy sidebar (search, multi-select, context menus), central offscreen FBO 3D Viewport (Scene/Game view, Perspective/Orthographic, Move/Rotate/Scale gizmos, Local/Global, snapping), Inspector, tabbed bottom drawer (`Assets`, `Console`, `Profiler`, `C# Scripting`, `Build & Export`, `Graphics & Lighting`), status bar, drag-and-drop importing, and persistent `editor_layout.ini`.
- **Advanced Rendering (`v0.27.0`):** Cook-Torrance GGX PBR shader, zero-dependency `.bmp`/`.tga`/`.ppm` + procedural textures, screen-space normal mapping, PCF 3×3 directional shadow mapping, procedural gradient skybox, ACES filmic tone mapping, optional bloom, sorted transparency, and `Low`/`Medium`/`High` presets keeping integrated GPUs fast.
- **Physics & Gameplay (`v0.28.0`):** `Box` (AABB), `Sphere`, and `Capsule` colliders, 32-bit collision layers & masks, raycasting & `overlapSphere`, `InputMap` action/axis mapping, `.hprefab` prefabs, and `SFX`/`Music`/`UI` audio channels.
- **C# Scripting (`v0.21–v0.29`):** Dynamic `.NET 8+` CoreCLR hosting via `hostfxr`, stable C-ABI v2 (`uint64_t` entity IDs), pure safe `Horizon.Core.dll` SDK (`GameBehaviour`, `Entity`, `Transform`, `Material`, `Physics.Raycast`, `Input`, `Time`, `Debug`, `Audio`, `Scene`), collectible `AssemblyLoadContext` hot-reloading, live Inspector `[SerializeField]` editing, exception isolation, Roslyn diagnostics, portable PDB generation, `.NET SDK` detection, and `.csproj` generation.
- **Game Platform & Export (`v0.30.0`):** `.hproj` project creation/templates (`Empty 3D`, `Sky Collector C#`), standalone runtime mode (`--game <project.hproj>`), `BuildPipeline` validation & export, and `dist/HorizonEngine-v0.30.0/` packaging.

## Directory Layout

```
include/horizon/   # Public C++20 headers
src/               # Engine implementation modules
managed/           # Horizon.Core.dll SDK & Horizon.Runtime.dll host
examples/          # FirstPlayable & SkyCollectorCS reference projects
docs/              # SDK, Editor, Rendering/Physics & Export guides
scripts/           # Packaging helper scripts
tests/             # 11 automated CTest + 3 interactive tests
archive/legacy/    # Preserved historical binaries
build/development/ # Debug builds
build/release/     # Release builds
dist/              # Packaged distributions
```

## Quick Start

See [BUILDING.md](BUILDING.md) for complete build steps.

```bat
cmake -S . -B build/release -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

Launch Editor or standalone game:

```bat
build\release\Horizon.exe
build\release\Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
```

## Documentation

- [CHANGELOG.md](CHANGELOG.md) — Full history (`v0.13.0` → `v0.30.0`)
- [BUILDING.md](BUILDING.md) — Requirements, build directories, testing, packaging
- [docs/EDITOR_GUIDE.md](docs/EDITOR_GUIDE.md) — Horizon Studio layout, workflows & controls
- [docs/RENDERING_AND_PHYSICS.md](docs/RENDERING_AND_PHYSICS.md) — PBR, shadows, skybox, colliders, layers, audio
- [docs/SCRIPTING_SDK.md](docs/SCRIPTING_SDK.md) — C# SDK, ABI v2, hot-reload, `.csproj` & debugging
- [docs/PROJECTS_AND_EXPORT.md](docs/PROJECTS_AND_EXPORT.md) — `.hproj`, standalone CLI & export pipeline

## Licensing

MIT License (`LICENSE`). See `HERL-DRAFT.md` for the proposed draft license (not active).
