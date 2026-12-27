# Horizon Engine

**Horizon Engine** is a lightweight, modular 3D game engine built with **C++20**, **OpenGL 3.3 Core**, **GLFW 3.4**, **Dear ImGui**, and **genuine .NET 8+ CoreCLR C# scripting**.

<details open>
<summary><strong>Project snapshot</strong></summary>

- **Current version:** 0.32.0
- **Brand / Identity:** Horizon Studio · Graphite (`#16171A`) · Dark Charcoal (`#1F2126`) · Antique Brass (`#C59B4E`) · Warm Silver (`#C8C4BC`)
- **Native Core:** C++20 · OpenGL 3.3 Core · GLFW 3.4 · Dear ImGui 1.91.9b
- **Scripting:** C# (.NET 8+ CoreCLR via `hostfxr`, C-ABI v2)
- **Scene / Project / Registry Formats:** `HORIZON_SCENE 2` (v1 compatible) · `HORIZON_PROJECT 1` · `HORIZON_ASSET_REGISTRY 1` · `.hprefab`
- **Automated Tests:** 14 CTest suites (13 native + 1 optional managed `ScriptingTest`)
- **Distribution:** `dist/HorizonEngine-v0.32.0/`

</details>

## What's New in v0.32.0 (Complete Viewport Interaction System)

- **Pivot Viewport Camera:** Right-click drag to **orbit** (hover never rotates camera), middle-click drag to **pan**, scroll wheel to **zoom** smoothly, **`F`** to focus selected object (or scene bounds), and **`Home`** to reset camera.
- **Exact Ray-Based Object Picking:** Left-click directly on visible scene meshes (or enabled lights) to select using Möller–Trumbore triangle intersection with transformed-AABB broadphase; empty space deselects; `Ctrl+Click` toggles multi-selection synchronized with Hierarchy and Inspector.
- **Interactive 3D Transform Gizmos:** Distance-scaled **Move** (X/Y/Z 4-fin arrows), **Rotate** (3 full 48-segment X/Y/Z rings), and **Scale** (X/Y/Z end-cubes + Antique Brass Uniform center cube) with hover/active feedback, Local/Global modes, configurable `SnapCfg` (`0.5` units / `15°` / `0.1`), `Escape` cancel, and multi-object single-transaction undo/redo.
- **Strict Input Priority State Machine:** `GizmoDrag` > `CameraOrbit`/`CameraPan` > `ObjectPick` > Editor UI, with `ImGui` capture protection and safe release outside viewport bounds.

## What's New in v0.31.0 (Stabilisation & Reliability)

- **Editor Correctness & Undo/Redo:** Pre-edit `EditorHistory` transaction snapshots for transforms and Inspector edits, full dirty-state tracking, Unsaved Changes modal (New/Open/Demo/New Project/Exit), Load Error dialog (no silent demo fallback), `WantCaptureKeyboard` shortcut guards, and interactive mouse-driven 3D Move/Rotate/Scale gizmos.
- **Portable Asset Pipeline:** `PathResolver` (normalized project-relative paths, traversal rejection, legacy absolute migration), `AssetRegistry` (`asset_registry.hreg` with stable FNV-1a GUIDs, duplicate filename disambiguation, change detection, missing-asset diagnostics), asset reimport, and generation-based GPU texture cache invalidation.
- **C# Scripting Stability:** C-ABI v2 `static_assert` layout verification, `World` destroyed-ID tombstones preventing ID aliasing, validate-before-unload collectible ALC hot-reload rollback, idempotent single-fire `OnDestroy`, GC-safe callback rooting, explicit `ScriptCallbackContext`, and configurable 4-tier compiler discovery.
- **Physics Reliability:** Uniform spatial-hash grid broadphase with `PhysicsStats` instrumentation, exact shape-specific `overlapSphere()`, improved Capsule-vs-Box, and exact `intersectRayCapsule()`.
- **Rendering & Decoder Hardening:** Safe BMP/TGA/PPM decoders (including TGA horizontal-origin fix & strict RLE bounds checks), validated `Framebuffer` resize/error logging, camera-focused texel-snapped directional shadows, and `droppedPointLights` warnings.
- **Atomic Export Pipeline:** Profile-aware `Development`/`Release` binary selection, hard failure on missing required script assemblies, staged atomic export, rich `export_manifest.txt`, and support for paths with spaces and nested assets.

## Known Limitations

- **Soft Glow (not full HDR bloom):** The optional bright-threshold glow in the PBR fragment shader is a single-pass lift, not multi-pass HDR separable Gaussian blur bloom.
- **Axis-Aligned Boxes (no OBB):** `Box` colliders use axis-aligned bounding boxes (AABB); rotated oriented box collisions are not implemented.
- **Point Light Cap:** Active point lights are capped at 8 (`droppedPointLights` warns in the Profiler when exceeded).
- **ImGui Docking:** Ships with Dear ImGui `v1.91.9b` master branch (no `docking` branch); uses a persistent split-pane IDE layout (`editor_layout.ini`).
- **Built-in Debugger:** No integrated breakpoint debugger inside Horizon Studio; use `/debug:portable` PDBs with an external debugger (VS Code / Visual Studio / Rider).
- **Supported Formats:** Only `.obj`, `.bmp`, `.tga`, `.ppm`, and `.wav` are supported (no PNG/JPG/FBX/glTF decoders).

## Directory Layout

```
include/horizon/   # Public C++20 headers
src/               # Engine implementation modules
managed/           # Horizon.Core.dll SDK & Horizon.Runtime.dll host
examples/          # FirstPlayable & SkyCollectorCS reference projects
docs/              # SDK, Editor, Rendering/Physics & Export guides
scripts/           # Packaging helper scripts
tests/             # 14 automated CTest + 3 interactive tests
archive/legacy/    # Preserved historical binaries
build/development/ # Debug builds
build/release/     # Release builds
dist/              # Packaged distributions
```

## Quick Start

### Option 1: Windows Installer (`v0.32.0`)

Build or run the Inno Setup Windows installer (`dist/HorizonEngine-0.32.0-Setup.exe`) for a guided installation with `.NET 8+` runtime checking, selectable components (`Core`, `Example Projects`, `Documentation`), Start Menu/Desktop shortcuts, optional `.hproj` Play Game association, and safe uninstallation. See [docs/INSTALLATION.md](docs/INSTALLATION.md) for full details.

```powershell
powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1
```

### Option 2: Build from Source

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

- [CHANGELOG.md](CHANGELOG.md) — Full history (`v0.13.0` → `v0.32.0`)
- [BUILDING.md](BUILDING.md) — Requirements, optional .NET configuration, testing, packaging
- [docs/INSTALLATION.md](docs/INSTALLATION.md) — Windows installer, runtime requirements, upgrading & uninstallation
- [docs/ROADMAP.md](docs/ROADMAP.md) — Completed `v0.32.0` baseline and planned roadmap through `v0.35.0`
- [docs/EDITOR_GUIDE.md](docs/EDITOR_GUIDE.md) — Horizon Studio layout, undo/redo transactions & interactive gizmos
- [docs/RENDERING_AND_PHYSICS.md](docs/RENDERING_AND_PHYSICS.md) — PBR, shadows, soft glow, broadphase, colliders & limits
- [docs/SCRIPTING_SDK.md](docs/SCRIPTING_SDK.md) — C# SDK, ABI v2, entity lifetime, compiler discovery & hot-reload
- [docs/PROJECTS_AND_EXPORT.md](docs/PROJECTS_AND_EXPORT.md) — Asset registry, relative paths, v0.30 migration & atomic export

## Licensing

MIT License (`LICENSE`). See `HERL-DRAFT.md` for the proposed draft license (not active).
