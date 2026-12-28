# Horizon Engine

**Horizon Engine** is a lightweight, modular 3D game engine built with **C++20**, **OpenGL 3.3 Core**, **GLFW 3.4**, **Dear ImGui**, and **genuine .NET 8+ CoreCLR C# scripting**.

<details open>
<summary><strong>Project snapshot</strong></summary>

- **Current version:** 0.37.1
- **Brand / Identity:** Horizon Studio · Graphite (`#16171A`) · Dark Charcoal (`#1F2126`) · Antique Brass (`#C59B4E`) · Warm Silver (`#C8C4BC`)
- **Native Core:** C++20 · OpenGL 3.3 Core · GLFW 3.4 · Dear ImGui 1.91.9b
- **Scripting:** C# (.NET 8+ CoreCLR via `hostfxr`, C-ABI v2)
- **Scene / Project / Material / Registry Formats:** `HORIZON_SCENE 2` (v1 compatible) · `HORIZON_PROJECT 1` · `HORIZON_MATERIAL 1` · `HORIZON_ASSET_REGISTRY 2` (v1 compatible) · `.hprefab`
- **Automated Tests:** 19 CTest suites (18 native + 1 optional managed `ScriptingTest`)
- **Distribution:** `dist/HorizonEngine-v0.37.1/`

</details>

## What's New in v0.37.1 (Critical Reliability Hotfix)

- **Transactional Project Opening & Rollback:** `ProjectManager::openProjectTransactional()` + `Editor::openProjectByPath()` now stage `.hproj`, assets, and startup scene before committing. Invalid configs, missing startup scenes, or corrupted startup scenes return `false`, preserve the exact error message, never fall back to the demo scene, never rewrite the asset registry, and leave any previously open project completely intact.
- **Website & Official Handbook Modernization:** Refreshed `website/` (`package.json`, `index.html`, pages, data) and all 8 parts of `HorizonEngine-Official-Documentation-v0.37.1.pdf` against the actual v0.37.1 source code.
- **Regression Suite:** Added `ProjectOpenHotfixTest` (19th CTest suite).

## What's New in v0.37.0 (Stability, Reliability & Release Quality)

- **Atomic Saves & Hardened Projects:** `ProjectManager::save()` and `EditorLayoutConfig::saveToFile()` use atomic `.tmp` + rename writes; project creation rejects invalid characters and refuses overwriting existing projects; project loading validates all fields and prevents path traversal.
- **Clean Project Switching:** `Editor::openProjectByPath()` clears stale asset/texture caches, undo history, selections, active Material Editor state, benchmark state, and export reports before opening another project.
- **Synced Material Undo/Redo:** `EditorHistory::MaterialUndoPatch` keeps `World`, `AssetManager`, live FBO preview, and `.hmat` files on disk synchronized across mixed undo/redo sequences.
- **Asset Registry Hardening:** Rejects empty or duplicate GUIDs and duplicate relative paths on load.
- **Profiler Fix & Automated 5-Scenario Benchmarks:** Fixed initial `Min 0.00 ms` frame reading and added `--run-benchmarks <outDir>` exporting genuine `Intel(R) Arc(TM) 130T` measurements to `out/benchmarks/v0.37.0/`.
- **18/18 Automated Tests:** Added `StabilityV37Test` verifying atomic saves, project hardening, material undo sync, registry duplicate rejection, noise filtering, and `HORIZON_SCENE 1` compatibility.

## What's New in v0.36.0 (Advanced Profiler & Performance Monitoring)

- **Async OpenGL 3.3 Core GPU Timer Queries:** Non-blocking 4-slot `GL_TIME_ELAPSED` query ring (`GpuTimerRing`) timing disjoint Shadow and Main passes via `GL_QUERY_RESULT_AVAILABLE` (never stalls GPU, never substitutes CPU time for GPU time).
- **2×2 Real-Time Profiler & Exact/Estimated Memory:** Configurable `60 / 180 / 360` zero-allocation history graphs for FPS, CPU Frame ms, GPU Render ms, and Win32 exact Working Set MB alongside estimated GPU texture/mesh MB and skipped GL bind counts.
- **GL State Caching Optimization:** Per-frame texture unit (`GL_TEXTURE0..4`) and VAO binding cache skips redundant binds and logs exact skipped counts.
- **Repeatable Benchmark Mode:** 5 scenarios (`Empty`, `Locomotive55Mesh`, `LargeObjectCount`, `TextureHeavy`, `MaterialHeavy`) separating warm-up/measurement frames, tracking startup spikes & VSync-limited pacing, with CSV/JSON export.
- **5 Performance Presets:** `Very Low`, `Low`, `Medium`, `High`, and `Custom` with clamped `0.5×–1.0×` viewport `renderScale`, persisted in `EditorPreferences`.

## What's New in v0.35.0 (Professional Material Editor)

- **Reusable `.hmat` Material Assets (`HORIZON_MATERIAL 1`):** Human-readable atomic save/load format with stable GUID, PBR surface properties, emission enable/color/intensity, 4 portable relative texture slots, UV scale/offset, filter/wrap modes, sanitization, and version/truncation validation.
- **Dedicated `Materials` Editor Tab:** Live isolated OpenGL 3.3 Core `256×256` FBO preview (`Sphere` / `Cube` / `Plane`, drag orbit, real `pbrShader`), live texture thumbnails with missing-file warnings, `New / Dup / Ren / Del`, `Convert Selected -> .hmat`, shared reference counter, and single-transaction undo/redo.
- **Live Shared Assignment & Relocation Portability:** Editing a `.hmat` propagates live to all referencing objects while preserving independent imported GLB sub-mesh materials; `HORIZON_SCENE 2` saves `MAT_REF` with inline fallback and warning resilience.

## What's New in v0.34.2 (Embedded GLB Texture Pipeline Fix)

- **Embedded GLB & `data:` URI Texture Decoding:** `TextureLoader::loadFromMemory()` + `GltfLoader` now extract and decode embedded PNG/JPEG/BMP/TGA/PPM images from GLB `bufferView`s and base64 `data:` URIs with MIME parsing and magic-byte sniffing.
- **Full PBR Material Mapping Across Multi-Mesh Imports:** Assigns `baseColorTexture`, `normalTexture`, split `metallicRoughnessTexture` (`G`/`B`), and `baseColorFactor` across every imported child mesh, with `TEXCOORD_0/1` preservation and one-shot missing-texture warnings.
- **Portable Save/Close/Reopen:** Embedded textures extract to `assets/imported/` (registered in `AssetRegistry`), and multi-mesh GLB sub-meshes use deterministic `#node:<idx>` keys so reloading a 55-mesh scene parses once with zero duplicated geometry.

## What's New in v0.34.1 (Performance Fix & Welcome Screen)

- **Cached Asset Browser Index:** Eliminates per-frame `recursive_directory_iterator`, duplicate-hash scans, and `hasChangedOnDisk`/`validateDependencies` disk checks — reducing 2,000-file idle CPU by **61.3%** (`1.938s` → `0.750s` per 3s).
- **Zero-Allocation Light Uniforms & Fast Startup:** Static uniform name arrays in `Renderer.cpp`, and 3D shadow/PBR passes pause while the Welcome Screen is shown.
- **Horizon Studio Welcome Screen:** Persistent `EditorPreferences` (`%LOCALAPPDATA%\HorizonEngine\preferences.ini`), `Create New Project`, native `Open Existing Project...`, `Open Sample Project`, `Recent Projects` (with `[Missing]` detection), `Project Storage` (`Open Folder` / `Change Location...`), verified documentation links, `What's New`, `Show Welcome Screen on Startup`, and `File → Welcome Screen`.

## What's New in v0.34.0 (Complete Asset Pipeline)

- **Dedicated Asset Browser:** Folder tree, `+ Create Folder`, Grid/List views (persisted in `editor_layout.ini`), search, type filters (`Models`, `Textures`, `Audio`, `Scenes`, `Prefabs`, `Scripts`), sorting, context menus, rename (GUID-preserving), delete with confirmation, missing/modified/duplicate badges, and direct **drag-and-drop into the Scene Viewport**.
- **glTF 2.0 & GLB Model Importing:** Powered by vendored MIT-licensed **`cgltf.h`**, preserving geometry, normals, UVs, PBR material properties, multi-mesh hierarchies, and external `.bin`/texture dependency tracking alongside `.obj`.
- **PNG & JPEG Texture Importing:** Powered by vendored MIT/Unlicense **`stb_image.h`** with pre-decode bounds checks (`8192×8192`, `128 MB`), alongside hardened `.bmp`, `.tga`, and `.ppm` decoders.
- **Asset Previews:** Real OpenGL texture thumbnails via `Renderer::getPreviewTextureId()`, interactive 3D wireframe orbit previews for models (drag orbit, wheel zoom, vertex/triangle/dep stats), and audio playback preview.
- **Asset Registry v2:** Tracks `importSettings` and `dependencies` (v1 backwards compatible), `moveOrRenameAsset()` preserving exact stable GUIDs, `findDuplicatesByHash()`, and verified full project directory relocation portability.

## What's New in v0.33.0 (Editor Refinement)

- **Resizable Panels & Versioned Layout:** Interactive 5 px vertical/horizontal splitters with minimum viewport protection, versioned `editor_layout.ini` (`HORIZON_LAYOUT 1`), legacy compatibility, and `View → Reset Workspace Layout`.
- **Tree Hierarchy & Scene Graph:** Recursive expandable/collapsible nodes, drag-and-drop parenting + `Scene Root` drop bar, cycle prevention (`World::canReparent`), inline `F2` rename, `Shift+Click` range select, and `Ctrl+F` search with breadcrumbs.
- **Multi-Object Inspector & Shortcuts:** Mixed-value Transform & Material delta editing (single undo transaction per drag), Reset/Remove buttons, plus guarded `Q/W/E/R`, `F2`, `Ctrl+F`, and `Ctrl+1/2/3` shortcuts.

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
- **Supported Formats:** `.obj`, `.gltf`, `.glb`, `.bmp`, `.tga`, `.ppm`, `.png`, `.jpg`/`.jpeg`, and uncompressed PCM `.wav` (no FBX, MP3, OGG, or skeletal glTF animation/rigging yet).

## Directory Layout

```
include/horizon/   # Public C++20 headers
src/               # Engine implementation modules
managed/           # Horizon.Core.dll SDK & Horizon.Runtime.dll host
examples/          # FirstPlayable & SkyCollectorCS reference projects
docs/              # SDK, Editor, Rendering/Physics & Export guides
scripts/           # Packaging helper scripts
tests/             # 15 automated CTest + 3 interactive tests
archive/legacy/    # Preserved historical binaries
build/development/ # Debug builds
build/release/     # Release builds
dist/              # Packaged distributions
```

## Quick Start

### Option 1: Windows Installer (`v0.34.0`)

Build or run the Inno Setup Windows installer (`dist/HorizonEngine-0.34.0-Setup.exe`) for a guided installation with `.NET 8+` runtime checking, selectable components (`Core`, `Example Projects`, `Documentation`), Start Menu/Desktop shortcuts, optional `.hproj` Play Game association, and safe uninstallation. See [docs/INSTALLATION.md](docs/INSTALLATION.md) for full details.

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

- [CHANGELOG.md](CHANGELOG.md) — Full history (`v0.13.0` → `v0.34.0`)
- [BUILDING.md](BUILDING.md) — Requirements, optional .NET configuration, testing, packaging
- [docs/INSTALLATION.md](docs/INSTALLATION.md) — Windows installer, runtime requirements, upgrading & uninstallation
- [docs/ROADMAP.md](docs/ROADMAP.md) — Completed `v0.34.0` baseline and planned roadmap
- [docs/EDITOR_GUIDE.md](docs/EDITOR_GUIDE.md) — Horizon Studio layout, undo/redo transactions & interactive gizmos
- [docs/RENDERING_AND_PHYSICS.md](docs/RENDERING_AND_PHYSICS.md) — PBR, shadows, soft glow, broadphase, colliders & limits
- [docs/SCRIPTING_SDK.md](docs/SCRIPTING_SDK.md) — C# SDK, ABI v2, entity lifetime, compiler discovery & hot-reload
- [docs/PROJECTS_AND_EXPORT.md](docs/PROJECTS_AND_EXPORT.md) — Asset registry, relative paths, v0.30 migration & atomic export

## Licensing

MIT License (`LICENSE`). See `HERL-DRAFT.md` for the proposed draft license (not active).
