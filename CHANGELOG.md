# Changelog

All notable changes to Horizon Engine are documented in this file.

## [0.32.0] — Complete Viewport Interaction System

### Viewport Camera Controls
- Added pivot-based editor camera orbit (`Camera::orbit`, RMB + drag only — hover never rotates camera), view-plane pan (`Camera::pan`, MMB + drag scaled by distance), smooth exponential zoom (`Camera::zoomToPivot`, scroll wheel), `focusOnBounds()` (`F` key, with scene-focus fallback), and `resetSceneView()` (`Home` key).
- Added configurable zoom limits (`minZoomDistance`/`maxZoomDistance`) and orbit/pan/zoom sensitivities while preserving the full existing `Camera` API and pitch clamping (`[-89°, +89°]`).

### Object Selection & Ray Picking
- Added `ViewportInteraction` (`include/horizon/Editor/ViewportInteraction.hpp`, `src/Editor/ViewportInteraction.cpp`) with exact Gauss-Jordan 4×4 matrix inversion, NDC ray unprojection supporting Perspective and Orthographic projections, transformed-AABB broadphase, and exact double-sided Möller–Trumbore ray-vs-triangle picking against real scene mesh geometry (plus selectable proxy spheres for enabled meshless lights).
- Integrated left-click selection, empty-space deselection, `Ctrl+Click` multi-selection toggle, selection synchronization with Hierarchy & Inspector, and automatic dead-entity selection pruning.

### Transform Gizmo System & Renderer Overhaul
- Upgraded `Renderer::renderGizmoOverlay` with dynamic VBO resizing, multi-selection antique brass highlight boxes, camera-distance-adaptive gizmo scaling, hover/active axis highlight feedback, and depth-disabled overlay rendering.
- **Move tool:** X (red), Y (green), Z (blue) shafts with 4-fin arrowhead cones and axis-constrained translation.
- **Rotate tool:** Full 48-segment X/Y/Z 3D rotation rings with ring-tangent drag math and Local/Global orientation.
- **Scale tool:** X/Y/Z shafts with 3D end-cube handles plus Antique Brass center Uniform scale cube handle (and `Shift` uniform scale), clamped safely above `0.05`.

### Interaction Priority, Snapping & Undo/Redo
- Implemented strict `ViewportInteractionMode` priority state machine (`GizmoDrag` > `CameraOrbit`/`CameraPan` > `ObjectPick` > Editor UI), respecting `ImGui::GetIO().WantCaptureKeyboard || WantTextInput` and releasing drags cleanly even if the cursor leaves the viewport.
- Added `Escape` cancellation restoring pre-drag transforms across all selected objects and discarding the active `EditorHistory` transaction.
- Added multi-object gizmo drag support committing **one** undo transaction per completed drag.
- Upgraded viewport toolbar with `Select`, `Move`, `Rotate`, `Scale`, `Global`/`Local`, `Snap`, `SnapCfg` popup (`0.5` units, `15°`, `0.1` scale — persisted in `editor_layout.ini`), `Focus`, and `Reset`.

### Testing
- Added `ViewportInteractionTest` (14th automated CTest suite) covering camera orbit/pan/zoom/pitch/focus/resize, offset-viewport ray generation, nearest-hit/hidden/destroyed picking, Move/Rotate/Scale gizmo hit-testing, Local vs Global basis, snapping, cancel transactions, and state-machine priority.

## [0.31.0] — Stabilisation, Reliability & Engineering Improvement Release

### Editor Stability & Undo/Redo
- Added `EditorHistory` multi-frame edit transaction API (`beginTransaction`, `commitTransaction`, `cancelTransaction`) with labels and snapshot limits (`src/Editor/EditorHistory.cpp`).
- Fixed transform Inspector undo bug so `DragFloat3` captures the true pre-edit state before mutation and commits a single undo entry per drag.
- Extended pre-edit undo and dirty-state tracking across Name, Tag, Visibility, Transform, Mesh, PBR Material, Light, Physics, Audio, and C# Script components/fields.
- Added Unsaved Changes modal (`Save & Continue` / `Don't Save` / `Cancel`) protecting New Scene, Load Scene, Load Demo, New Project, and Exit actions.
- Added Load Error popup (no silent fallback to demo scene on failed `--game`/`--scene` loads).
- Guarded editor keyboard shortcuts with `ImGui::GetIO().WantCaptureKeyboard || WantTextInput`.
- Implemented interactive mouse-driven 3D Move/Rotate/Scale gizmos in the viewport (`handleViewportGizmoDrag`) with screen-space axis hit-testing, Local/Global support, snapping, Shift uniform scale, and undo transactions.
- Added multi-object mixed-value notice and bulk Show/Hide All controls in the Inspector.

### Engine Initialization & Entity Lifetime
- Added explicit `EngineInitStage` tracking with strict reverse-order rollback during `Engine::shutdown()` on partial initialization failure.
- Added `destroyedIds` tombstone tracking, `isEntityAlive(id)`, `wasEntityDestroyed(id)`, `getRevision()`, and `markModified()` on `World` to prevent destroyed entity ID aliasing and invalid managed callbacks.

### Project Asset Pipeline & Portability
- Added `PathResolver` (Windows slash normalization, project-root containment / traversal rejection, safe legacy absolute-to-relative migration) and `AssetRegistry` (`asset_registry.hreg`, stable FNV-1a GUIDs, content hashes, atomic save/load, `scanDirectory`, change detection, missing-asset tracking).
- Integrated `AssetRegistry` into `AssetManager` using canonical relative-path keys so duplicate filenames in different folders (e.g. `assets/terrain/stone.bmp` vs `assets/buildings/stone.tga`) remain distinct.
- Added `importProjectAssets`, `reimportAsset`, `reimportAllChanged`, `removeTexture`, missing-asset diagnostics, and generation-based GPU texture cache invalidation (`Renderer::invalidateTexture` / `clearTextureCache`).
- Updated `ProjectManager` with `ASSET_REGISTRY` support and automatic registry initialization/scanning on project creation and open.
- Updated `SceneSerializer` with optional `projectRoot` and `AssetManager*` for portable relative OBJ paths, safe legacy absolute migration, and non-crashing missing-asset logging.

### C# Scripting Stability (ABI v2 preserved)
- Added compile-time `static_assert` layout verification on `ScriptInterop.hpp` C-ABI structs (`ScriptVec3`, `ScriptFieldInfo`).
- Replaced scattered static callback pointers in `ScriptEngine` with explicit `ScriptCallbackContext` and added `isEntityAlive(id)` guards on entity callbacks.
- Updated `ScriptHost.cs` `LoadScriptAssembly` to validate candidate collectible `AssemblyLoadContext` before unloading the previous ALC, preserving working scripts on failed reload.
- Added idempotent `SafeDestroyBehaviour` / `Destroyed` flag to prevent repeated `OnDestroy` calls and pinned `activeBridge` against GC collection.
- Improved `ScriptCompiler` discovery priority: explicit user path → `HORIZON_CSC`/`CSC` env vars → Visual Studio Roslyn `csc.exe` → `dotnet/sdk` `csc.dll`.

### Physics Improvements
- Replaced unrestricted all-pairs simulation checks with a lightweight uniform spatial-hash grid broadphase (`setBroadphaseCellSize`, sorted packed pair deduplication, `largeBodies` fallback >64 cells).
- Added `PhysicsStats` instrumentation (`totalBodies`, `broadphaseCandidatePairs`, `allPairsBaseline`, `narrowphaseTests`, `collisionsDetected`, `stepTimeMs`) surfaced in the Profiler tab.
- Implemented exact shape-specific `overlapSphere()` (Sphere, Capsule, Box), improved Capsule-vs-Box closest-point collision, and exact `intersectRayCapsule()` (shaft + hemispheres).
- Explicitly documented that rotated oriented boxes (OBB) are not implemented (`Box` remains axis-aligned AABB).

### Rendering & Decoder Hardening
- Hardened `TextureLoader` against malformed files: `kMaxTextureDim = 8192`, `kMaxDecodedBytes = 128 MB`, integer overflow checks, BMP `dibSize`/`pixelOffset`/`BI_BITFIELDS`/`INT32_MIN` guards, TGA horizontal-origin (`desc & 0x10`) fix, strict TGA RLE incomplete/bounds checks, and PPM payload overflow checks.
- Hardened `Framebuffer` creation, resizing, invalid dimensions, `glGenFramebuffers == 0`, incomplete status logging, and null-FBO bind guard.
- Improved directional shadow camera to focus on the camera forward view with texel snapping to reduce shimmering.
- Added `droppedPointLights` warning counter (max 8 active point lights) surfaced in the Profiler tab.
- Honestly renamed the single-pass bright-threshold lift to **Soft Glow** (not full multi-pass HDR separable Gaussian blur bloom).

### Build, Export & Testing
- Hardened `BuildPipeline` with profile-aware executable resolution (`Development` → `build/development/Horizon.exe`, `Release` → `build/release/Horizon.exe`), hard error on missing required script DLL, atomic staging directory export, post-copy verification, rich `export_manifest.txt`, quoted `RunGame.bat` supporting spaces, and `asset_registry.hreg` validation/copying.
- Guarded `ScriptingTest` in `CMakeLists.txt` behind `ROSLYN_CSC AND DOTNET_SHARED_DIRS` so missing .NET prerequisites skip honestly rather than failing/misreporting.
- Added `EditorStabilityTest` and `AssetPipelineTest`, and expanded `PhysicsTest`, `ScriptingTest`, and `ProjectAndSystemsTest` (13 automated CTest suites when .NET prerequisites are present).

## [0.30.0] — Game Development Platform, Cleanup & Modernization

- Added `ProjectManager` (`.hproj` creation from `Empty3D` and `SkyCollectorCS` templates, save/load, asset scanning).
- Added `BuildPipeline` (project validation, dependency detection, `Development`/`Release` export profiles, standalone game export with `RunGame.bat` and `export_manifest.txt`).
- Added standalone runtime CLI flags (`--game <project.hproj>`, `--scene <file.hscene>`, `--version`).
- Upgraded `examples/SkyCollectorCS/` into a complete `.hproj` reference project.
- Standardized repository build/distribution layout (`build/development/`, `build/release/`, `dist/HorizonEngine-v0.30.0/`).
- Archived legacy root artifacts (`Horizon_v0.14.exe`, `HorizonEngine_0.13_Editor_Patch.zip`) into `archive/legacy/` and removed stale `main.obj`.
- Modernized documentation (`BUILDING.md`, `docs/EDITOR_GUIDE.md`, `docs/RENDERING_AND_PHYSICS.md`, `docs/PROJECTS_AND_EXPORT.md`, `docs/SCRIPTING_SDK.md`, `README.md`).
- Added `ProjectAndSystemsTest` (11th automated CTest suite).

## [0.29.0] — C# Scripting Evolution (ABI v2)

- Upgraded C-ABI interop contract to `kScriptingAbiVersion = 2`.
- Exposed `Material.Metallic`, `Material.Roughness`, `Physics.Raycast`, and `Audio.Play(clip, vol, AudioChannel)` to C# scripts.
- Upgraded `ScriptCompiler` with `.NET SDK` detection + install guidance, structured Roslyn diagnostic parsing (`ScriptDiagnostic`), portable PDB generation (`/debug:portable`), 4 script templates, and `.csproj` generation for external IDEs.

## [0.28.0] — Physics & Gameplay Expansion

- Extended `PhysicsBody` and `PhysicsWorld` with `Sphere` and `Capsule` colliders (preserving `Box`/AABB), 32-bit collision layers & masks, `isCharacterController` flag, and `overlapSphere()`.
- Added `InputMap` named input action mapping and axis evaluation.
- Added `Prefab` (`.hprefab`) save and spawn utilities preserving PBR materials, textures, physics, audio, and C# scripts.
- Upgraded `AudioEngine` with independent `SFX`, `Music`, and `UI` audio channels.

## [0.27.0] — Advanced OpenGL 3.3 Core Rendering

- Added zero-dependency `TextureLoader` (`.bmp`, `.tga`, `.ppm`) and `GpuTexture` plus built-in procedural textures (`white`, `checker`, `grid`, `metal_brushed`, `stone`, `flat_normal`).
- Added `Framebuffer` for offscreen viewport rendering and directional depth-only shadow maps.
- Extended `Material` with PBR parameters (`metallic`, `roughness`, `ao`, `emissiveColor`, `emissiveIntensity`, `alpha`, `transparent`, albedo/normal/metallic/roughness map names).
- Upgraded `Renderer` to Cook-Torrance GGX PBR shader with screen-space normal mapping, PCF 3×3 directional shadow mapping, procedural gradient skybox, ACES filmic tone mapping, optional bright-pass bloom, back-to-front sorted transparency, and Orthographic camera support.
- Updated `GraphicsSettings` presets (`Low`, `Medium`, `High`) to preserve integrated GPU performance.

## [0.26.0] — Horizon Studio Editor Overhaul

- Introduced official Horizon Engine visual identity (`EditorTheme`): **Graphite**, **Dark Charcoal**, **Antique Brass**, and **Warm Silver**.
- Replaced floating panels with a structured split-pane IDE shell: main menu bar, toolbar, left Hierarchy sidebar, central offscreen FBO Viewport (`Scene View` / `Game View`, `Persp` / `Ortho`, antique brass selection box & gizmo axes), right Inspector sidebar, bottom tabbed drawer (`Assets`, `Console`, `Profiler`, `C# Scripting`, `Build & Export`, `Graphics & Lighting`), and bottom status bar.
- Added persistent workspace layout (`editor_layout.ini`), multi-object selection (`Ctrl+Click`), Hierarchy context menus, grid/angle snapping, Local/Global gizmo toggle, drag-and-drop asset importing, New Project dialog, and About Horizon Engine dialog.

## [0.25.0] — Standalone C# Packaging, SDK & Complete C# Example Game

- Added `examples/SkyCollectorCS/` complete C# game (`GameManager.cs`, `PlayerController.cs`, `CoinSpinner.cs`, `HazardPatrol.cs`, `sky_collector_cs.hscene`).
- Added automated CMake builds via Roslyn `csc.exe` producing `managed/Horizon.Core.dll`, `managed/Horizon.Runtime.dll`, `managed/Horizon.runtimeconfig.json`, and `scripts/SkyCollectorCS.Scripts.dll`.
- Added `scripts/package_game.ps1` standalone packaging helper.
- Added complete SDK documentation in [docs/SCRIPTING_SDK.md](docs/SCRIPTING_SDK.md).
- Added end-to-end automated `ScriptingTest` executing real .NET CoreCLR hosting, Roslyn compilation, lifecycle callbacks, `[SerializeField]` overrides, `GetComponent<T>()`, exception safety, collectible ALC hot-reload, and `SkyCollectorCS` gameplay.

## [0.24.0] — Inspector Script Properties, Hot-Reload & Scene Serialization

- Integrated live C# script attachment, enable/disable toggles, removal, and editable `[SerializeField]` properties (`float`, `int`, `bool`, `string`, `Vec3`) into the Editor Inspector.
- Added Editor **C# Scripting** panel (`View -> C# Scripting`) with .NET runtime status, exception counter, assembly loader, hot-reload button, and script template creator.
- Added collectible `AssemblyLoadContext` hot-reload preserving serialized field values without locking DLL files on disk.
- Extended `HORIZON_SCENE 2` serialization with optional `SCRIPT` and `SCRIPT_FIELD` entries while retaining full backwards compatibility with `HORIZON_SCENE 1` and earlier v2 scenes.

## [0.23.0] — C# Lifecycle Callbacks, Engine APIs & Exception Safety

- Implemented `Awake()`, `Start()`, `Update(float)`, `FixedUpdate(float)`, `OnCollisionEnter(Entity)`, `OnTriggerEnter(Entity)`, and `OnDestroy()` dispatch.
- Exposed `Transform`, `Material`, `PhysicsBody`, `Input`, `Time`, `Debug`, `Audio`, and `Scene` C# APIs via the stable C-ABI interop table.
- Supported multiple scripts per `GameObject` and cross-component communication (`GetComponent<T>()`, `GetComponents<T>()`).
- Wrapped every managed lifecycle invocation in exception handlers forwarding diagnostics to native `Logger` without crashing C++.

## [0.22.0] — Horizon.Core C# SDK & Script Compiler

- Added `managed/Horizon.Core/` pure safe C# SDK (`Vec3`, `KeyCode`, `SerializeFieldAttribute`, `Entity`, `GameBehaviour`, `EngineBridge`, components, and static APIs).
- Added `ScriptCompiler` wrapping Roslyn `csc.exe` with response-file compilation and C# script template generation.
- Added `ScriptComponent` attachment support on `GameObject` with safe cloning/duplication in `World`.

## [0.21.0] — .NET CoreCLR Runtime Hosting & C-ABI Interop

- Added `include/horizon/Scripting/ScriptInterop.hpp` defining the stable C-ABI contract (`kScriptingAbiVersion = 1`) using `uint64_t` entity IDs.
- Added `DotNetHost` dynamically loading .NET 8+ `hostfxr.dll` / `libhostfxr.so` and binding `[UnmanagedCallersOnly]` entry points in `Horizon.Runtime.dll`.
- Added `managed/Horizon.Runtime/ScriptHost.cs` and `managed/Horizon.runtimeconfig.json`.
- Added `ScriptEngine` managing runtime lifecycle, context binding, and safe script execution.

## [0.20.0] — First Playable Game & Release Polish

- Added `PlayableGame` ("Horizon Sky Collector") — a playable 3D arcade demo built directly on Horizon Engine's `World`, `AssetManager`, `PhysicsWorld`, `AudioEngine`, `Camera`, `Renderer`, and `Editor`.
- Added seamless Editor Mode ↔ Play Mode toggling (`F5` or menu/button) with automatic `World` and `Camera` snapshot backup and restore.
- Added Play Mode HUD with score, coins collected, lives, elapsed timer, best time, Pause (`P`), Restart (`R`), Victory, and Game Over screens.
- Added third-person smooth follow camera, patrolling hazards, rotating collectible pyramids, elevated jump platforms, corner beacon point lights, and sound effects.
- Added `examples/FirstPlayable/sky_collector.hscene` (HORIZON_SCENE v2) and guide.
- Added `Core/Version.hpp` as the single source of truth for engine and scene format versions.
- Added automated `WorldAndGameTest` covering hierarchy, duplication, undo/redo, and the full playable game loop.

## [0.19.0] — Audio System

- Added `AudioEngine` with zero external dependencies (uses Windows WinMM `PlaySoundA` for async playback and supports a headless mode for automated testing and non-Windows platforms).
- Added RIFF/WAVE PCM loader supporting 8-bit and 16-bit mono/stereo WAV files from disk or memory with strict header validation.
- Added procedural WAV sound synthesis (`click`, `jump`, `coin`, `hit`, `win`, `lose`) with smooth attack/decay envelopes.
- Added `AudioSource` component on `GameObject` (serialized in `HORIZON_SCENE 2`).
- Added Editor Audio panel with master volume, mute toggle, WAV loading, and clip preview.
- Added automated `AudioTest` regression tests.

## [0.18.0] — Physics Foundation

- Added `PhysicsBody` component (`Static`, `Dynamic`, `Kinematic`, mass, gravity scale, restitution, friction, velocity, half-extents, auto-bounds, grounded flag, trigger volumes).
- Added `PhysicsWorld` with fixed-timestep accumulation, gravity integration, narrowphase AABB-AABB collision detection and MTV impulse resolution, surface friction, and trigger overlap events.
- Added `PhysicsWorld::raycast()` against world-space object AABBs.
- Added Physics Body editor section in the Inspector and physics timing readout in the Profiler.
- Added automated `PhysicsTest` regression tests.

## [0.17.0] — Lighting & Graphics Settings

- Added `Light` component supporting `Directional` and `Point` lights (`color`, `intensity`, `range`, `direction`).
- Extended `Material` with `ambientStrength`, `diffuseStrength`, `specularStrength`, `shininess`, and `unlit` flag.
- Upgraded `Renderer` to an OpenGL 3.3 Core Blinn-Phong shader supporting hemisphere-tinted ambient, 1 directional light, up to 8 attenuated point lights, unlit fast path for integrated GPUs, and soft tonemapping.
- Added interleaved vertex buffers (`position`, `normal`, `uv`) and inverse-transpose 3x3 normal matrices.
- Added optional ground reference grid and RGB origin axes renderer.
- Added `GraphicsSettings` with `Low`, `Medium`, and `High` quality presets, lighting toggle, backface culling toggle, wireframe mode, VSync toggle, clear color, and max point light limit.
- Added `Window::setVSync()`, `Window::setTitle()`, and `Shader` uniform location caching (`setBool`, `setMat3`).
- Added Editor Lighting & Graphics panel.

## [0.16.0] — Expanded Scene Editor Workflows

- Added `EditorHistory` bounded snapshot undo/redo stack (`Ctrl+Z` / `Ctrl+Y`).
- Added `GameObject` renaming, tags, visibility toggles, and parent-child hierarchy with cycle-safe world transform resolution and safe child unparenting on delete.
- Added `World::findObjectById`, `findObjectByName`, `duplicateObject`, `generateUniqueName`, and `cloneInto`.
- Upgraded `SceneSerializer` to `HORIZON_SCENE 2` (saving ambient lighting, tags, visibility, parenting, materials, primitives, custom OBJ references, lights, physics bodies, and audio sources) while preserving full backwards compatibility with `HORIZON_SCENE 1`.
- Added `SceneStorage::deleteScene` with strict path-traversal protection.
- Upgraded Editor with top menu bar, keyboard shortcuts (`Ctrl+S`, `Ctrl+Z`, `Ctrl+Y`, `Ctrl+D`, `Delete`, `F5`), hierarchy search filter, visibility checkboxes, object badges, parent selector, mesh switcher, and live `Console` log panel (`Core/Logger`).
- Added `Camera::setPosition`, `setYawPitch`, `setZoom`, `lookAt`, `Up`/`Down` movement (`E`/`Q`).

## [0.15.0] — Asset Management & Model Importing

- Added `Core/Math.hpp` lightweight C++20 math library (`Vec3`, `Mat4`, `AABB`, `Ray`, normal matrix, radians/degrees helpers).
- Extended `Mesh` with interleaved `Vertex` data (position, normal, UV), automatic face normal generation, local AABB computation, and 5 procedural primitives: `Cube`, `Plane`, `Sphere`, `Cylinder`, and `Pyramid`.
- Added zero-dependency Wavefront `.obj` parser (`Assets/ObjLoader`) supporting `v`, `vt`, `vn`, `f` (triangles, quads, n-gons fan-triangulated, negative indices) with validation.
- Added `AssetManager` for cached primitive reuse, OBJ importing, and unused-asset cleanup.
- Added Editor Assets panel with OBJ import UI and cache management.
- Added automated `MathTest` and `AssetsTest`.

## [0.14.8] — Complete Profiler Integration

- Extended `Profiler` with frame-time history ring buffer, min/max/average frame time metrics, `RenderStats` (object count, visible objects, draw calls, vertices, triangles, mesh cache count, active lights), and `ScopedTimerMs`.
- Wired `RenderStats` and physics/render/UI timing breakdowns into `Engine` and `Renderer`.
- Added live Editor Profiler panel with `ImGui::PlotLines` frame-time graph.
- Expanded `ProfilerTest` coverage.

## [0.14.7.2] — Engine Profiler Integration

- Integrated the Profiler into the Engine main loop.
- Recorded raw frame duration before delta-time clamping.
- Exposed mutable and read-only profiler access via `Engine::getProfiler()`.

## [0.14.7.1] — Core Engine Profiler

- Added standalone `Profiler` class with rolling-window FPS and frame-time measurement.
- Added validation for invalid frame-time samples and automated `ProfilerTest`.

## [0.14.6] — Atomic Scene Saving & Regression Testing

- Implemented atomic temp-file scene saving with platform-specific replacement and cleanup.
- Expanded `SceneSerializerTest` and integrated CTest.

## [0.14.5] — Scene Browser & Automatic Storage

- Added `SceneStorage` for `%LOCALAPPDATA%\HorizonEngine\Scenes\`.
- Added Scene Browser, Save/Save As, filename validation, and `SceneStorageTest`.

## [0.14.0 – 0.14.4] — Scene Serialization & Editor Management

- Added `HORIZON_SCENE 1` serialization, stable numeric GameObject IDs, temp-World safe loading, and unsaved-change protection.

## [0.13.0] — First Integrated Scene Editor

- Added Dear ImGui Scene Hierarchy, Inspector, object creation/deletion, and material color editing.
