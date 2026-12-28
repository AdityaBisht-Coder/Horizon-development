# Horizon Engine — Development Roadmap (v0.32.0 – v0.35.0)

This roadmap defines Horizon Engine's completed **v0.32.0**, **v0.33.0**, and **v0.34.0** releases alongside planned targets for **v0.35.0+**. Dates are intentionally omitted for future milestones—releases ship when acceptance criteria are genuinely met and verified.

All future items are **planned targets**, not completed features. Horizon Engine remains committed to **C++20**, **OpenGL 3.3 Core**, **GLFW**, **Dear ImGui**, **.NET 8+ CoreCLR C# scripting (ABI v2)**, lightweight performance on integrated GPUs, and free MIT-licensed open-source development.

---

## Completed: v0.34.0 — Complete Asset Pipeline

**Status:** Completed & Verified (15/15 Release & Debug CTest suites, MSVC `/W4`, 0 warnings)

- **Dedicated 3-Pane Asset Browser:** Folder tree (`+ Create Folder`), Grid/List views (persisted in `editor_layout.ini`), search, type filters, sorting, right-click context menus, duplicate content-hash & missing-asset badges, rename (GUID-preserving), delete confirmation, and **viewport drag-and-drop**.
- **glTF 2.0 & GLB Model Importing:** Vendored MIT **`external/cgltf/cgltf.h`** via `GltfLoader` preserving geometry, normals, UVs, PBR metallic-roughness factors, two-pass multi-mesh node hierarchies, and external `.bin`/texture dependency tracking alongside `.obj`.
- **PNG & JPEG Texture Importing:** Vendored MIT/Unlicense **`external/stb/stb_image.h`** with pre-decode dimension/memory bounds (`8192×8192`, `128 MB`), preserving hardened BMP/TGA/PPM decoders.
- **Asset Previews:** Real OpenGL texture thumbnails (`Renderer::getPreviewTextureId()`), interactive 3D wireframe orbit model preview, and audio preview playback.
- **Asset Registry v2 (`HORIZON_ASSET_REGISTRY 2`):** Backwards compatible with v1, storing `importSettings` and `dependencies`, stable GUID preservation on rename/move, duplicate hash detection, and verified full project directory relocation portability.

---

## Completed: v0.33.0 — Editor Refinement

**Status:** Completed & Verified (15/15 Release & Debug CTest suites, MSVC `/W4`, 0 warnings, real GUI screenshot verified)

- **Resizable Panels & Versioned Layout:** 5 px vertical/horizontal splitters with antique-brass highlights, minimum viewport clamp, versioned `editor_layout.ini` (`HORIZON_LAYOUT 1`), legacy `v0.32.0` compatibility, and `View → Reset Workspace Layout`.
- **Tree Hierarchy & Scene Graph:** Recursive expandable/collapsible `ImGui::TreeNodeEx` nodes, drag-and-drop parenting + `Scene Root` drop bar, cycle prevention (`World::canReparent`), inline `F2` rename, `Shift+Click` range selection, and `Ctrl+F` search breadcrumbs.
- **Multi-Object Inspector & Shortcuts:** Mixed-value Transform & PBR Material delta editing (single undo transaction per drag), Reset/Remove controls, plus guarded `Q/W/E/R`, `F2`, `Ctrl+F`, and `Ctrl+1/2/3` shortcuts.
- **Automated Coverage:** Added `EditorRefinementTest` (15th CTest suite).

---

## Completed Baseline: v0.32.0 — Viewport Interaction System

**Status:** Completed & Verified (14/14 Release & Debug CTest suites, MSVC `/W4`, 0 warnings)

- **Pivot-based viewport camera:** RMB + drag orbit (clamped `[-89°, +89°]`), MMB + drag distance-scaled pan, scroll-wheel smooth exponential zoom, `F` focus selected object (with scene-bounds fallback), `Home` reset scene view, hover never rotates camera.
- **Ray-based object picking:** Exact Gauss-Jordan 4×4 matrix inversion, NDC unprojection (Perspective & Orthographic), transformed-AABB broadphase, double-sided Möller–Trumbore ray-vs-triangle picking against real scene geometry, proxy spheres for meshless lights, `Ctrl+Click` multi-selection toggle, empty-space deselection, Hierarchy/Inspector synchronization, and dead-entity pruning.
- **Interactive 3D transform gizmos:** Move (shafts + 4-fin cones), Rotate (48-segment 3D X/Y/Z rings with tangent drag), Scale (shafts + 3D end-cubes + Antique Brass uniform center handle / `Shift` uniform scale), distance-adaptive scaling, hover/active highlights, Local/Global toggle, and configurable snapping (`SnapCfg`: `0.5` units / `15°` / `0.1` scale).
- **Interaction priority & undo/redo:** `ViewportInteractionMode` state machine (`GizmoDrag` > `CameraOrbit`/`CameraPan` > `ObjectPick` > Editor UI), ImGui input guards, mouse release outside viewport, `Escape` cancel restoring pre-drag state, and one `EditorHistory` transaction per completed multi-object drag.
- **Automated coverage:** Added `ViewportInteractionTest` (14th CTest suite).

---

## Planned: v0.33.0 — Asset Pipeline & Content Creation

**Status:** Planned Target (not yet implemented)

### Goals
Make day-to-day asset importing, previewing, organizing, and editing practical without compromising Horizon Engine's lightweight zero-bloat philosophy or project portability.

### Proposed Features
- **PNG and JPEG texture support** alongside existing BMP, TGA, and PPM decoders (with strict bounds/overflow security hardening matching `v0.31.0`).
- **glTF 2.0 model importing** (static meshes, materials, and texture references) preserving existing `.obj` support.
- **Asset thumbnails and previews** inside the Asset Browser for textures, models, and prefabs.
- **Drag-and-drop asset placement** from the Asset Browser directly into the 3D scene viewport using existing ray placement.
- **Asset dependency tracking** inside `asset_registry.hreg` (showing which scenes, materials, and prefabs reference each asset).
- **Material editing improvements** in the Inspector (live texture slot previews, clear/assign workflows, side-by-side parameter editing).
- **Enhanced reimport and missing-asset diagnostics** (batch repair, relink-to-file UI, inline status badges).

### Dependencies
- Stable `PathResolver`, `AssetRegistry` (`.hreg` GUIDs), and generation-based GPU texture cache invalidation (completed in `v0.31.0`).
- Viewport unprojection ray math in `ViewportInteraction` (completed in `v0.32.0`) for drag-and-drop placement.
- Careful evaluation of lightweight single-header/MIT decoders (e.g., `stb_image` / `cgltf`) vs minimal custom decoders.

### Technical Risks
- Decoder security vulnerabilities (malformed PNG/JPEG/glTF memory amplification, invalid indices, integer overflow).
- Integrated GPU VRAM pressure from cached thumbnails and larger textures.
- glTF coordinate-system/handedness and PBR metallic-roughness channel packing mismatches.
- Maintaining backwards compatibility with existing `HORIZON_ASSET_REGISTRY 1` and `HORIZON_SCENE 1/2` files.

### Acceptance Criteria
- Verified PNG, JPEG, and glTF 2.0 assets load cleanly with negative fuzz/malformed-file tests passing.
- Existing BMP, TGA, PPM, OBJ, and WAV assets continue loading identically.
- Deleting or moving a referenced asset reports clear missing-asset diagnostics and offers relinking without crashing.
- Drag-and-drop from Asset Browser places an entity at the expected viewport position with undo/redo support.
- Asset thumbnails render smoothly without blocking the editor main loop on integrated GPUs.
- Save → close → reopen project round-trip preserves all new texture/model assignments via relative paths and GUIDs.

### Deferred Features (Outside v0.33.0)
- Skeletal animation / skinned glTF rigs and blend shapes.
- FBX importing (proprietary/heavy SDK footprint).
- Audio streaming formats (MP3/OGG) beyond uncompressed PCM WAV.
- Full asset baking / texture compression pipelines (BCn/KTX2).

---

## Planned: v0.34.0 — Physics, Gameplay & Runtime

**Status:** Planned Target (not yet implemented)

### Goals
Strengthen gameplay simulation fidelity, collision authoring, and editor-to-runtime state isolation so multi-level C# and native games are dependable to build and test.

### Proposed Features
- **Improved rigid-body physics** (stability tuning, angular damping/sleep thresholds, cleaner impulse/friction response).
- **Oriented Bounding Box (OBB) colliders** allowing rotated box collisions alongside existing AABB, Sphere, and Capsule shapes.
- **Collision layers and masks** refinements with clear Inspector matrix UI and runtime query filtering.
- **Trigger events** (`OnTriggerEnter` / `OnTriggerStay` / `OnTriggerExit`) dispatched reliably to C# behaviours and native listeners.
- **Better audio and gameplay integration** (reliable playback triggers, pause/resume sync with Play state, cleaner clip error handling).
- **Play-in-Editor and reliable Stop/Restart** guarantees ensuring Play → Pause → Stop → Restart leaves zero mutated editor state.
- **Strict runtime/editor state isolation** (separate runtime `World` snapshot lifecycle from authored editor scene state).
- **C# gameplay API improvements** (preserving `kScriptingAbiVersion` compatibility or versioning cleanly if extended; trigger callbacks, enhanced input/physics queries).

### Dependencies
- Spatial-hash broadphase, exact Capsule raycast/`overlapSphere`, and `PhysicsStats` (completed in `v0.31.0`).
- `World` tombstone entity IDs and `ScriptCallbackContext` lifecycle guards (completed in `v0.31.0`).
- Automated scene/project persistence and `BuildPipeline` staging (completed in `v0.31.0`).

### Technical Risks
- OBB vs OBB / OBB vs Capsule (SAT / GJK) numerical edge cases and performance cost on low-end CPUs.
- Trigger event ordering bugs when entities are destroyed inside callbacks.
- Subtle cross-boundary lifetime or GC issues if new C# callbacks are added without careful ABI validation.
- Incomplete state restoration on Stop leaving dangling audio voices or stale C# static fields.

### Acceptance Criteria
- Automated physics tests verify OBB rotated collisions, trigger enter/stay/exit ordering, and deterministic fixed-timestep behavior.
- Play → modify runtime transforms/physics/spawn entities → Stop restores the exact pre-Play scene with zero dirty-state drift.
- Destroying an entity inside a trigger callback never crashes or invokes subsequent callbacks on the dead ID.
- Existing `SkyCollectorCS` and `FirstPlayable` games run cleanly without regressions.
- Exported standalone release builds match Play-in-Editor gameplay behavior.

### Deferred Features (Outside v0.34.0)
- Full 3D rigid-body constraint solver (hinges, ragdolls, vehicles, soft bodies).
- Built-in terrain heightmap sculpting or navigation meshes (NavMesh).
- Networked multiplayer synchronization.
- 3D positional spatial audio / HRTFDSP graphs.

---

## Planned: v0.35.0 — Professional Editor & Developer Experience

**Status:** Planned Target (not yet implemented)

### Goals
Elevate Horizon Studio into a cohesive, configurable, diagnosable desktop workspace with streamlined profiling, C# debugging feedback, and automated project export validation.

### Proposed Features
- **Resizable and dockable panels** (evaluating migration to the Dear ImGui `docking` branch with safe layout persistence).
- **Better hierarchy and grouping** (parent-child transforms or folder grouping, drag-to-reparent/reorder, cleaner filtering).
- **Multi-object Inspector improvements** (true mixed-value indicators, per-axis editing, unified batch undo transactions).
- **C# debugging and error reporting** (clickable Roslyn compiler diagnostics jumping to file/line, clearer managed stack traces, IDE launch integration).
- **CPU/GPU profiling improvements** (per-subsystem frame timings, draw-call/triangle breakdown, history graphs).
- **Build configurations and export presets** (saved multi-profile export configs, window title/resolution/startup scene options).
- **Project templates** (expand beyond `Empty3D` and `SkyCollectorCS` with minimal 3D starter templates).
- **Automated project validation** (pre-export checklist covering missing assets, broken scripts, empty scenes, and runtime dependencies).

### Dependencies
- Pre-edit `EditorHistory` transactions and dirty-state tracking (completed in `v0.31.0`).
- `ViewportInteraction` selection/multi-selection synchronization (completed in `v0.32.0`).
- Asset dependency tracking from `v0.33.0` and reliable Play/Stop isolation from `v0.34.0`.

### Technical Risks
- Upgrading Dear ImGui to the `docking` branch could alter layout files or expose subtle backend/input regressions.
- Parent-child transform hierarchy requires careful scene format migration (`HORIZON_SCENE`) while preserving v1/v2 backward compatibility.
- GPU timer queries (`GL_TIME_ELAPSED`) may not be universally available or fast across all OpenGL 3.3 integrated drivers (must degrade gracefully).
- C# debugger attachment complexity inside embedded CoreCLR without inflating dependencies.

### Acceptance Criteria
- Panels resize, dock, undock, and persist reliably across restarts without breaking viewport picking or mouse capture.
- Multi-object Inspector edits display accurate mixed values and commit a single undo transaction.
- Automated pre-export validation catches missing assets, missing script DLLs, and invalid startup scenes before producing an export directory.
- Profiling panel stays responsive and low-overhead on integrated GPUs even when timer queries are unsupported.
- All project templates create, open, play, and export cleanly on a fresh Windows x64 installation.

### Deferred Features (Outside v0.35.0)
- Built-in embedded C# code editor or full visual debugger inside Horizon Studio.
- Visual shader graph / node-based scripting.
- Multi-pass HDR post-processing stack and deferred rendering pipeline (evaluated separately from editor ergonomics).
- Cross-platform Linux/macOS binary releases and Authenticode CI code signing.
