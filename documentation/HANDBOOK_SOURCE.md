# Horizon Engine — Official Technical Handbook 2.0 (v0.39.2)

**Engine Version:** 0.39.2 | **Scripting ABI:** v4 | **Asset Registry:** v2 | **CTest Suites:** 39  
**License:** MIT License (`LICENSE`) — Horizon Engine core only (no proprietary commercial game assets included)  

---


---

# Part I — Foundations & Workflow

*Engine philosophy, installation, source builds, and Horizon Studio*

Horizon Engine pairs a compact native C++20 core with a modern desktop editor, OpenGL 3.3 Core PBR rendering, optional Jolt Physics v5.7.0, built-in spatial audio, and real .NET 8+ CoreCLR C# scripting. Part I introduces the engine honestly and walks from installation through your first project and daily Horizon Studio workflow.


## Chapter 1: Introduction & Engine Philosophy

Horizon Engine (v0.39.2) is a free, open-source (MIT-licensed) 3D game engine and desktop editor designed to run smoothly on integrated GPUs and modest Windows x64 hardware without sacrificing a real native C++20 architecture.


### 1.1 Core Design Principles

- Lightweight first: Targets OpenGL 3.3 Core so integrated GPUs (such as Intel Arc 130T and Intel UHD) render comfortably without requiring Vulkan, DX12, or dedicated VRAM.
- Clean native/managed boundary: Performance-critical rendering, physics, audio, and asset pipelines stay in C++20 while gameplay logic runs in safe C# over a stable C-ABI v4 contract.
- Explicit contracts &amp; honesty: Missing dependencies, unsupported formats, and incomplete integrations are documented and reported openly rather than masked by silent fallbacks.
- Strict product separation: Horizon Engine and Horizon Studio are open-source (MIT). Commercial games built with the engine are separate and their proprietary assets, models, maps, and audio recordings are never included in the public repository or installers.


### 1.2 Technology Stack Summary

| Layer | Technology | Default / Status | License |
| --- | --- | --- | --- |
| Core Engine | C++20, CMake 3.20+, MSVC /W4 | Implemented | MIT |
| Graphics | OpenGL 3.3 Core, GLAD, GLFW 3.4 | Implemented | MIT / zlib |
| Editor UI | Dear ImGui v1.91.9b (non-docking split panes) | Implemented | MIT |
| Assets &amp; Images | cgltf, stb_image, stb_image_write | Implemented | MIT / Public Domain |
| Scripting | C# (.NET 8+ CoreCLR via hostfxr) | ABI v4 (Implemented) | MIT |
| Physics | Built-in AABB backend + Jolt Physics v5.7.0 | Jolt compiled ON; runtime default horizon | MIT |
| Audio | 32-voice WinMM mixer + Win32 Media Foundation | Built-in default; FMOD adapter OFF | MIT / OS |
| Packaging | PowerShell + Inno Setup 6 | Implemented | Inno Setup License |


### 1.3 Capability Status at a Glance

> **STATUS:** Implemented in Editor &amp; Runtime: PBR forward renderer, shadow mapping, 3-pane Asset Browser, .hmat material editor, Asset Registry v2, C# ABI v4 hot-reload, built-in audio mixer, GPU profiler, and atomic staged game export.Library / C++ Only (no Editor tab yet): AnimationSystem CPU skinning, ProceduralWorldManager chunk streaming, Vehicle/VFX/HUD reusable C++ modules.Optional / Limited: FMOD Studio adapter (HORIZON_ENABLE_FMOD=OFF), single-pass Soft Glow (not Gaussian bloom), no .fbx or .ogg decoder, and no embedded C# breakpoint debugger.


### 1.4 Canonical Documentation Map

This handbook mirrors the canonical Phase 2 Markdown structure under docs/index.md (38 public documents organized into getting-started/, manual/, architecture/, developer-guide/, tutorials/, and troubleshooting.md). Legacy top-level Markdown files remain as redirect stubs for link and installer compatibility.


## Chapter 2: Installation, Source Build & First Project


### 2.1 System Requirements

| Component | Minimum | Recommended |
| --- | --- | --- |
| Operating System | Windows 10 (64-bit / x64) | Windows 11 (64-bit / x64) |
| Processor | Dual-core x64 CPU | Quad-core+ x64 CPU |
| Memory | 4 GB RAM | 8–16 GB RAM |
| Graphics | OpenGL 3.3 Core compatible GPU | Modern integrated (Intel Arc) or dedicated GPU |
| Disk Space | ~150 MB free | 1 GB+ for projects, caches &amp; builds |
| .NET Runtime | .NET 8.0+ x64 Runtime (hostfxr.dll) | .NET 8/9/10 SDK (needed to compile new C# scripts) |

> **NOTE:** managed/Horizon.runtimeconfig.json targets net8.0 with rollForward: LatestMajor. Playing exported games or opening Horizon Studio requires only the .NET 8+ Runtime — the full SDK is only needed when compiling new custom C# scripts.


### 2.2 Installing the Prebuilt Release

1. Download HorizonEngine-0.39.2-Setup.exe from the official GitHub Releases page (AdityaBisht-Coder/Horizon-development).
2. Verify the SHA-256 checksum against the attached checksums-v0.39.2.txt file.
3. Run Setup (unsigned community build; Windows SmartScreen may prompt for confirmation).
4. Select Full (Editor + public SkyCollectorCS sample + docs) or Minimal (Editor &amp; runtime).
5. Launch Horizon Studio from the Start Menu. User projects under Documents\Horizon Projects are never deleted on uninstall.


### 2.3 Building from Source (Windows PowerShell)

Open an x64 Native Tools Command Prompt for Visual Studio (or initialize vcvars64.bat) so cl.exe is on PATH. Public builds leave HORIZON_ENABLE_FMOD=OFF and compile Jolt Physics v5.7.0 ON by default:

```powershell
git clone https://github.com/AdityaBisht-Coder/Horizon-development.git
cd Horizon-development

# Configure pure open-source Release build (Jolt ON, FMOD OFF)
cmake -S . -B build/release_nofmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF
cmake --build build/release_nofmod --target Horizon

# Verify binary version & launch Editor
.\build\release_nofmod\Horizon.exe --version
.\build\release_nofmod\Horizon.exe
```

> **TIP:** To run all 39 automated CTest suites, build the entire CMake directory without --target Horizon (see Chapter 16).


### 2.4 End-to-End Development Workflow & Welcome Screen

*[Vector Diagram: dev_workflow]*

![Figure 2.2 — Real Horizon Studio Welcome Screen (public capture from the v0.34.1 UI series; layout and Antique Brass palette remain current in v0.39.2). Displays Create/Open Project, default Project Storage, Recent Projects, and Documentation links.](assets/welcome_screen_v0341.png)
*Figure 2.2 — Real Horizon Studio Welcome Screen (public capture from the v0.34.1 UI series; layout and Antique Brass palette remain current in v0.39.2). Displays Create/Open Project, default Project Storage, Recent Projects, and Documentation links.*


### 2.5 Creating or Opening Your First Project

From the Welcome Screen click Create New Project, pick a destination folder, and choose either Empty 3D (PBR) or Sky Collector (C#). To launch the public C# sample directly from the command line:

```powershell
# Open SkyCollectorCS inside Horizon Studio Editor
.\build\release\Horizon.exe --project examples\SkyCollectorCS\SkyCollectorCS.hproj

# Run SkyCollectorCS directly as a standalone game
.\build\release\Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
```

> **WARNING:** src/main.cpp parses explicit --flag value pairs only. Passing a bare positional path (Horizon.exe MyGame.hproj) is ignored and opens the default editor window.


## Chapter 3: Horizon Studio Editor Workflow

Horizon Studio uses a calm, high-contrast industrial palette: Graphite (#16171A), Dark Charcoal (#1F2126), Antique Brass (#C59B4E), and Warm Silver (#C8C4BC). All workspace panels resize via 5 px splitters and persist in editor_layout.ini (HORIZON_LAYOUT 1), kept strictly separate from .hscene files.

![Figure 3.1 — Real Horizon Studio main workspace (public v0.34.0 capture): top toolbar, resizable Hierarchy panel, Scene Viewport with grid and Move gizmo, Inspector, and 3-pane Asset Browser displaying obelisk.obj, brass_checker, and steel_grid thumbnails.](assets/editor_v034_populated.png)
*Figure 3.1 — Real Horizon Studio main workspace (public v0.34.0 capture): top toolbar, resizable Hierarchy panel, Scene Viewport with grid and Move gizmo, Inspector, and 3-pane Asset Browser displaying obelisk.obj, brass_checker, and steel_grid thumbnails.*


### 3.1 Core Panels & Layout Persistence

- Hierarchy (Ctrl+1): Recursive scene-graph tree with drag-and-drop parenting (cycles blocked by World::canReparent()), inline rename (F2), search with parent breadcrumbs (Ctrl+F), and multi-selection (Ctrl+Click, Shift+Click).
- Scene Viewport: Live OpenGL 3.3 FBO viewport supporting ray-pick selection, Move/Rotate/Scale gizmos, grid, and direct drag-and-drop of models, textures, prefabs, and scenes from the Asset Browser.
- Inspector (Ctrl+2): Multi-object mixed-value editing for Visibility, Transform (single undo transaction per drag), PBR Material, Light, Physics, Audio Source, and C# [SerializeField] fields.
- Bottom Drawer (Ctrl+3): Tabbed workspace hosting Assets (3-pane browser), Materials (.hmat editor), Console, Profiler, C# Scripting, Build &amp; Export, and Graphics &amp; Lighting.
- Reset Layout: Choose View → Reset Workspace Layout anytime to recover default split sizes.


### 3.2 Viewport Camera & Keyboard Shortcuts

| Input | Action |
| --- | --- |
| RMB + Drag | Orbit camera around pivot (clamped to [-89°, +89°]) |
| MMB + Drag | Pan camera along view plane |
| Mouse Wheel | Smooth exponential zoom (or orthoSize in Orthographic mode) |
| Q / W / E / R | Select / Move / Rotate / Scale gizmo tool |
| F / Home | Focus selected object bounds / Reset scene camera |
| Left-Click / Ctrl+Click | Ray-pick select / Toggle multi-selection |
| Escape | Cancel active gizmo drag and restore pre-drag transform |
| Ctrl+S / Ctrl+Z / Ctrl+Y | Save scene / Undo / Redo |
| Ctrl+D / Delete / F2 | Duplicate / Delete / Inline rename selected entity |
| Ctrl+F / Ctrl+1..3 | Search Hierarchy / Toggle Hierarchy, Inspector, Bottom Drawer |
| F5 | Enter / exit Play Mode (live scripts &amp; physics) |
| Tab | Toggle optional legacy free-fly capture (WASD/EQ + mouse) |

> **TIP:** Every viewport shortcut respects ImGui::GetIO().WantCaptureKeyboard || WantTextInput, so typing in search boxes or Inspector fields never triggers accidental camera moves or Play Mode toggles.

![Figure 3.2 — Real Horizon Studio viewport displaying the public Sky Collector arena scene with transform gizmo axes, lit platforms, and active Move tool.](assets/editor_v034_capture.png)
*Figure 3.2 — Real Horizon Studio viewport displaying the public Sky Collector arena scene with transform gizmo axes, lit platforms, and active Move tool.*


### 3.3 Reliable Project Opening & Error Handling

Since v0.37.1, ProjectManager::openProjectTransactional() and Editor::openProjectByPath() enforce strict failure semantics: a failed configuration load or missing startup scene never returns success, never clears the welcome-screen error state, and never silently replaces the failed project with the default demo scene. Existing asset_registry.hreg files are preserved if transactional persistence fails.


---

# Part II — Core Engine, Scenes & Assets

*Initialization stages, Entity-Component model, Asset Registry v2, and PBR materials*

Part II examines how Horizon Engine structures its native C++20 runtime, manages entity lifetimes safely across scripts and physics, tracks project assets with stable GUIDs, and authors reusable .hmat PBR material assets.


## Chapter 4: Core Engine Architecture

Horizon Engine cleanly separates its native C++20 engine core (include/horizon/ and src/) from the Horizon Studio editor UI and from managed C# gameplay scripts. Heavyweight or optional dependencies (Jolt Physics, FMOD Studio) stay isolated behind PIMPL wrappers and abstract interfaces.

*[Vector Diagram: architecture]*


### 4.1 Repository Module Map

| Module | Headers | Primary Responsibility |
| --- | --- | --- |
| Core / Profiler | include/horizon/Core/ | Version constants, logging, RenderStats, BenchmarkSession |
| Engine &amp; Entry | include/horizon/Engine.hpp, src/main.cpp | CLI parsing, EngineInitStage lifecycle, main loop |
| Platform / Input | include/horizon/Platform/, Input/ | GLFW 3.4 window, OpenGL 3.3 context, InputMap |
| Renderer | include/horizon/Renderer/ | PBR forward pass, FBOs, shadows, fog, LOD, instancing, GpuTimerRing |
| Scene | include/horizon/Scene/ | World, GameObject, MaterialAsset, prefabs, serialization |
| Assets | include/horizon/Assets/ | AssetRegistry v2, PathResolver, OBJ/glTF/GLB/texture loaders |
| Physics | include/horizon/Physics/ | Built-in AABB/grid, Jolt v5.7.0 adapter, vehicle physics |
| Audio | include/horizon/Audio/ | IAudioBackend, 32-voice WaveOut/MF, optional FMOD |
| Animation &amp; VFX | include/horizon/Animation/, VFX/ | Keyframe/skinning library, vehicle rigs, lighting, smoke/skids |
| Scripting | include/horizon/Scripting/ | DotNetHost, ScriptCompiler, ScriptEngine (ABI v4) |
| WorldGen &amp; UI | include/horizon/WorldGen/, UI/ | Procedural chunks/biomes/roads, map registry, analog HUD |
| Editor &amp; Project | include/horizon/Editor/, Project/ | Dear ImGui panels, undo/redo, ProjectManager, BuildPipeline |


### 4.2 Engine Initialization Stages

Engine::initialize() advances through 12 explicit EngineInitStage states so startup failures report exact diagnostics and roll back safely in reverse order:

Uninitialized → Logging → Window → OpenGLContext → Renderer → AssetManager → AudioEngine → PhysicsWorld → ScriptEngine → SceneSetup → Editor → FullyInitialized


### 4.3 Frame Loop Execution

*[Vector Diagram: game_loop]*

In Editor mode, the loop polls GLFW events, runs fixed-step physics and scripts only when Play Mode (F5) is active, renders the scene into the Viewport FBO, draws Dear ImGui, swaps buffers, and polls asynchronous GPU timer queries from GpuTimerRing without stalling the pipeline.


## Chapter 5: Entities, Components & Scenes

Scenes in Horizon Engine are owned by World and composed of GameObject entities identified by unique, non-reusable uint64_t IDs. Components are attached directly to each entity for predictable memory layout, straightforward serialization, and fast inspector reflection.

*[Vector Diagram: entity_component]*


### 5.1 Entity Lifetime Safety (Tombstone IDs)

When an entity is destroyed, World records its ID in a tombstone set (destroyedIds) so newly spawned entities never reuse a destroyed entity's ID. Every native callback invoked from C# checks World::isEntityAlive(id) before touching entity state, preventing dangling-pointer crashes if a script caches an old Entity handle.


### 5.2 Hierarchy & Coordinate System

*[Vector Diagram: scene_hierarchy]*

*[Vector Diagram: transform_axes]*


### 5.3 Scene Format (HORIZON_SCENE 2)

Defined by kSceneFormatVersion = 2 in include/horizon/Core/Version.hpp, the serializer reads both legacy HORIZON_SCENE 1 and current HORIZON_SCENE 2 files seamlessly. Version 2 adds C# script bindings and persisted [SerializeField] values:

```text
SCRIPT "SkyCollectorCS.CoinSpinner" 1 2
SCRIPT_FIELD "SpinSpeed" float 125
SCRIPT_FIELD "ScoreValue" int 100
```


### 5.4 Reusable Prefabs (.hprefab)

Save any entity (or hierarchy branch) as a .hprefab file via the Hierarchy context menu (Save as Prefab). Prefabs preserve transforms, PBR material references, texture assignments, lights, physics colliders, audio sources, and attached C# scripts with their serialized fields.


### 5.5 Multi-Object Editing & Undo Transactions

The Editor records grouped undo/redo transactions (Ctrl+Z / Ctrl+Y) so dragging a Transform slider or spawning a multi-mesh GLB creates a single clean history step. Mixed values across multi-selected entities are surfaced explicitly in the Inspector.


## Chapter 6: Asset Pipeline & PBR Materials

Horizon Engine tracks project assets through Asset Registry v2 (HORIZON_ASSET_REGISTRY 2, defined in include/horizon/Assets/AssetRegistry.hpp). Assets are keyed by stable FNV-1a GUIDs and normalized forward-slash project-relative paths, preventing filename-stem collisions and preserving references across editor-driven renames.

*[Vector Diagram: asset_pipeline]*


### 6.1 Supported Asset Formats

| Category | Supported Formats | Decoder / Notes |
| --- | --- | --- |
| 3D Models | .obj, .gltf, .glb | ObjLoader &amp; vendored cgltf.h; preserves hierarchies, PBR factors, and dependency URIs. No .fbx support. |
| Textures | .png, .jpg/.jpeg, .bmp, .tga, .ppm, .hdr | stb_image.h + hardened BMP/TGA/PPM loaders; .hdr ACES-tonemapped to RGBA8. Limits: 8192 px max, 128 MB max decoded. |
| Materials | .hmat (HORIZON_MATERIAL 1) | 4 texture slots (albedoMap, normalMap, metallicMap, roughnessMap), filter/wrap modes, UV scale/offset, emission. |
| Audio | .wav; Win32: .mp3, .m4a, .aac, .wma, .flac | Built-in PCM WAV + Windows Media Foundation. No .ogg decoder. |
| Engine Data | .hproj, .hscene, .hprefab, .hreg, .cs | Plain-text versioned manifests, scenes, prefabs, registry, and C# scripts. |


### 6.2 Asset Registry v2 Hardening

- Strict load validation: Accepts version 1 or 2 only; rejects empty GUIDs/paths, duplicate GUIDs, and duplicate relative paths.
- Path security (PathResolver): Rejects directory traversal (..) and absolute paths outside the project root; migrates legacy in-project absolute paths safely.
- Atomic persistence: Writes updates to a temporary file and replaces the existing registry reliably without deleting the previous file first on Windows.
- Duplicate content detection: findDuplicatesByHash() flags identical files across folders inside the Asset Browser.
- GUID-safe rename/move: Always rename or relocate assets inside the Editor Asset Browser so AssetManager::renameOrMoveAsset() preserves GUIDs and migrates caches.

![Figure 6.2 — Real 55-mesh GLB import with embedded textures (public Loco55Textured benchmark asset, v0.34.2 capture): 57 scene objects, 56 draw calls, 672 triangles, and live Frame Time (ms) graph.](assets/glb_textured_v0342.png)
*Figure 6.2 — Real 55-mesh GLB import with embedded textures (public Loco55Textured benchmark asset, v0.34.2 capture): 57 scene objects, 56 draw calls, 672 triangles, and live Frame Time (ms) graph.*


### 6.3 Reusable PBR Materials (.hmat)

Defined in include/horizon/Scene/MaterialAsset.hpp (kMaterialAssetFormatVersion = 1), .hmat assets decouple surface definitions from individual meshes. The Editor's Materials tab provides a live FBO sphere/cube/plane preview, shared reference count, one-click Apply to Selected, and generation-tracked GPU texture re-uploads whenever source textures are reimported.

![Figure 6.3 — Real Horizon Studio Materials tab (public v0.36.0 capture, outer desktop bleed cropped in memory): authoring AntiqueBrass.hmat with Metallic/Roughness/AO sliders, metal_brushed albedo &amp; flat_normal slots, and live FBO preview.](assets/material_editor_v0350.png)
*Figure 6.3 — Real Horizon Studio Materials tab (public v0.36.0 capture, outer desktop bleed cropped in memory): authoring AntiqueBrass.hmat with Metallic/Roughness/AO sliders, metal_brushed albedo &amp; flat_normal slots, and live FBO preview.*


---

# Part III — Rendering, Physics, Audio & Animation

*OpenGL 3.3 Core PBR, Jolt v5.7.0, hybrid audio backends, and animation status*

Part III documents the simulation and presentation subsystems that power Horizon Engine v0.39.2. Every implemented capability is separated clearly from optional local SDKs and C++-only library modules not yet wired into the Editor UI.


## Chapter 7: Rendering Architecture (OpenGL 3.3 Core)

Horizon Engine's core renderer is a forward OpenGL 3.3 Core Cook-Torrance GGX PBR pipeline engineered for broad compatibility across integrated and dedicated GPUs. Since v0.38.0 it also includes frustum culling, multi-level LOD groups, GPU instancing, and atmospheric fog.

*[Vector Diagram: rendering_pipeline]*


### 7.1 Implemented Pipeline Features

- Forward PBR shading: Cook-Torrance GGX NDF, Fresnel-Schlick, Smith geometry term, tangent-free screen-space dFdx/dFdy normal mapping, emissive &amp; occlusion maps (texture units 5 &amp; 6), and KHR_materials_pbrSpecularGlossiness import conversion.
- Directional shadow mapping: Depth-only FBO shadow pass with texel snapping (reduces shimmering), 3×3 PCF soft sampling, and slope-scaled bias.
- Skybox &amp; tone mapping: Procedural sky gradient with sun disc or .hdr equirectangular environment map, Fresnel reflections, ACES filmic tone mapping, and sRGB gamma output.
- Alpha modes &amp; state caching: Opaque, Mask (alphaCutoff including shadow cutouts), and back-to-front sorted Blend transparency, plus doubleSided support and redundant texture/VAO bind skipping tracked in RenderStats.
- Culling, LOD &amp; Instancing (v0.38.0): Gribb–Hartmann 6-plane Frustum culling with Arvo AABB transforms, LODGroup (kMaxLodLevels = 4 with hysteresis), InstancedGroup with per-instance transforms &amp; RGB tint, and FogSettings (None/Linear/Exp/Exp2 + height falloff).


### 7.2 Quality Presets (GraphicsSettings)

| Preset | Lighting / PBR | Shadow Map | Point Lights | Notes |
| --- | --- | --- | --- | --- |
| Very Low | Unlit / Off | Off | 0 | renderScale = 0.65, reduced vegetation |
| Low | Fast path | Off | Minimal | Designed for low-end integrated GPUs |
| Medium (default) | Full PBR | 1024×1024 PCF | Up to 4 | Balanced default preset |
| High | Full PBR | 2048×2048 PCF | Up to 8 | Enables single-pass Soft Glow |
| Custom | User-defined | User-defined | Up to 8 | Manual tuning via Graphics &amp; Lighting tab |

> **LIMITATION:** Core Renderer Boundaries: Active point lights are capped at 8 (excess enabled lights are reported honestly in RenderStats::droppedPointLights). The optional Soft Glow toggle is a single-pass bright-threshold lift — not a multi-pass separable HDR Gaussian bloom pipeline. Deferred G-buffer rendering, Cascaded Shadow Maps (CSM), SSAO, SSR, and EBO indexed meshes are not part of the core Renderer.cpp pipeline.

![Figure 7.2 — Real Horizon Studio PBR lighting scene (public v0.33.0 capture): directional SunLight paired with warm/silver accent lights illuminating metallic brass and dielectric surfaces.](assets/editor_v033_capture.png)
*Figure 7.2 — Real Horizon Studio PBR lighting scene (public v0.33.0 capture): directional SunLight paired with warm/silver accent lights illuminating metallic brass and dielectric surfaces.*


### 7.3 GPU Cache & Framebuffer Safety

Reimporting a texture increments TextureData::generation so the renderer cleanly re-uploads GPU handles; disk-backed textures release CPU pixels after upload via releaseCpuPixels(). Framebuffers validate dimensions (≤ 8192 px), handle allocation failures, and log incomplete FBO states to the Console.


## Chapter 8: Physics & Jolt Integration (v5.7.0)

Horizon Engine supports two selectable physics backends declared in include/horizon/Physics/PhysicsBackend.hpp: the lightweight built-in PhysicsWorld (runtime default) and Jolt Physics v5.7.0 (MIT, compiled ON by default via HORIZON_ENABLE_JOLT=ON and selected via --physics jolt).

*[Vector Diagram: physics_backend]*


### 8.1 Comparing Physics Backends

| Feature | Built-in (--physics horizon) | Jolt v5.7.0 (--physics jolt) |
| --- | --- | --- |
| Compile Flag | Always compiled | HORIZON_ENABLE_JOLT=ON (default) |
| Runtime Default | Yes | Opt-in via CLI / launch options |
| Broadphase | Uniform spatial-hash grid (default cell 4.0) | Jolt BVH broadphase |
| Box Colliders | AABB only (no rotated OBB) | Full rotated rigid bodies &amp; mesh shapes |
| Queries | Exact Box/Sphere/Capsule raycast &amp; overlap | Jolt raycasts &amp; surface queries |
| Wheeled Vehicles | 120 Hz custom VehiclePhysics | VehicleConstraint + WheeledVehicleController |
| C# Exposure | POD structs only | Zero Jolt headers/types leaked to C# |


### 8.2 Built-In Broadphase, Layers & Queries

The built-in backend replaces unrestricted all-pairs tests with a deduplicated spatial-hash grid (setBroadphaseCellSize) routing oversized bodies (&gt;64 cells) through a safe fallback list. PhysicsStats reports totalBodies, broadphaseCandidatePairs, allPairsBaseline, narrowphaseTests, collisionsDetected, and stepTimeMs in the Profiler tab. All pairs and queries honor 32-bit layer/mask filtering.


### 8.3 Surface Classification & Backend Dispatch

PhysicsBackend.hpp defines SurfaceMaterialType (DryAsphalt, WetAsphalt, Gravel, Grass, Dirt) and classifySurfaceFromName() so traction and audio respond consistently across worlds. ScriptEngine dispatches vehicle creation, stepping, transform sync, reset, and destruction to the selected backend without duplicate simulation or silent fallback.

> **NOTE:** Use --physics jolt whenever you need rotated oriented bounding boxes (OBB), static triangle-mesh collision shapes, or Jolt wheeled-vehicle dynamics.


## Chapter 9: Audio Engine & Optional FMOD Studio

Audio flows through the abstract IAudioBackend interface (include/horizon/Audio/AudioBackend.hpp). The built-in 32-voice software mixer is always available and requires no proprietary SDK; an optional FMOD Studio adapter exists for local builds with a separately licensed SDK.

*[Vector Diagram: audio_architecture]*


### 9.1 Built-In Audio Engine (AudioEngine)

- Software mixer: 32-voice stereo 44.1 kHz Win32 WaveOut (winmm) mixer supporting looping, pitch resampling (0.1×–4.0×), pause/resume/stop, voice stealing, and tanh soft limiting.
- 3D spatialization &amp; channels: Distance attenuation and equal-power stereo panning relative to listener orientation, plus independent SFX, Music, and UI channel volumes/mutes under master volume (default 0.7).
- Built-in synthesized clips: "click", "jump", "coin", "hit", "win", and "lose" require zero external files.
- Headless mode: AudioEngine::initialize(headless=true) mixes deterministically without opening an OS device (used by CTest).


### 9.2 Supported Audio File Formats

| Format | Decoder | Platform |
| --- | --- | --- |
| .wav | Built-in PCM WAV parser | Cross-platform |
| .mp3, .m4a, .aac, .wma, .flac | Windows Media Foundation (mfplat, mfreadwrite, mfuuid) | Windows (Win32) only |
| .ogg | Not implemented | Convert to .wav, .flac, or .m4a |


### 9.3 Optional FMOD Studio Adapter (HORIZON_ENABLE_FMOD)

FMOD Studio is proprietary middleware and is never bundled inside this repository or public Windows installers. HORIZON_ENABLE_FMOD defaults to OFF. When built locally with -DHORIZON_ENABLE_FMOD=ON -DHORIZON_FMOD_SDK_ROOT=&lt;path&gt;, FmodAudioBackend implements strict bank loading (allowFallbackToBuiltIn = false by default) and deep AudioEventDiagnostic telemetry reporting real vs. virtual voices, bus gains, and RMS/peak signal audibility.

> **LIMITATION:** Built-in DSP reverb and .ogg decoding are not implemented. Verify FMOD licensing terms directly before redistributing any FMOD-enabled build.


## Chapter 10: Animation Systems

Horizon Engine contains two distinct animation capabilities: a reusable C++ skeletal/keyframe animation library (AnimationSystem.hpp) and a runtime-ready node-based vehicle rig controller (available in both C++ and C# via VehicleVisualController).

> **STATUS:** Honest Integration Boundary: AnimationSystem (keyframe playback, glTF animation loading, and CPU skinning via SkinData) is Library / C++ Only in v0.39.2 — it is verified by AnimationAndCameraV373Test but is not yet wired into the Horizon Studio Editor UI or the main Renderer draw path.


### 10.1 Core Animation Library (include/horizon/Animation/AnimationSystem.hpp)

- Math &amp; curves: Quat quaternion math, AnimationInterpolation (Step, Linear, CubicSpline), and AnimationPath (Translation, Rotation, Scale).
- Playback: AnimationPlayer evaluates tracks over time and applies TRS updates.
- CPU skinning: SkinData, SkinJoint, and VertexSkinWeight structures compute skinned vertex positions on the CPU.
- Import: GltfAnimationLoader extracts glTF animation clips and skins alongside cgltf geometry.


### 10.2 Procedural & Node-Based Animation (Implemented in Runtime)

For immediate animated gameplay inside Horizon Studio and C# scripts today, use either:

- ProceduralAnim (C# static helper): Lerp, MoveTowards, LerpAngle, and SpinLocal(entity, degreesPerSec, deltaTime).
- VehiclePartRig &amp; VehicleVisualController (C# &amp; C++): Rest-pose-anchored cached node bindings driving steering wheels, front wheel steer/spin, suspension compression, doors, bonnet, boot, pedals, gear levers, and instrument needles with zero heap allocations inside Update().


### 10.3 Automated Verification

Keyframe interpolation, quaternion slerp, skinning math, and vehicle rig rest-pose constraints are covered continuously by AnimationAndCameraV373Test and VehicleAnimationTest.


---

# Part IV — Scripting, Vehicles, Worlds & VFX

*.NET 8+ CoreCLR ABI v4, reusable vehicle modules, procedural streaming, and VFX*

Part IV covers gameplay scripting over Horizon Engine's stable C-ABI v4 alongside the engine's reusable automotive, procedural world-generation, and physics-driven VFX modules.


## Chapter 11: C# Scripting & Native ABI v4

Horizon Engine embeds the real .NET 8+ CoreCLR runtime dynamically via hostfxr. Native C++20 subsystems stay insulated behind a versioned C-ABI table (HorizonNativeApi, kScriptingAbiVersion = 4) with compile-time static_assert struct-layout guards inside ScriptInterop.hpp.

*[Vector Diagram: scripting_abi]*


### 11.1 Compiler Discovery Order & Limitation

1. Explicit user-configured path (ScriptCompiler::setConfiguredCompilerPath).
2. Environment variables: HORIZON_CSC, then CSC.
3. Visual Studio Build Tools / Community / Professional / Enterprise Roslyn csc.exe on Windows.
4. Fallback scan of C:/Program Files/dotnet/sdk/*/Roslyn/bincore/csc.dll.

> **LIMITATION:** ScriptCompiler::compileScripts() invokes the discovered path directly ("&lt;csc&gt;" @"&lt;rsp&gt;"). If Windows discovery falls through to step 4 (csc.dll), set HORIZON_CSC to a Roslyn csc.exe or build your script assembly externally with dotnet build. Horizon Studio has no embedded breakpoint debugger — compile with /debug:portable PDBs and attach VS Code, Visual Studio, or Rider.


### 11.2 Horizon.Core API Surface (27 Public Types)

| Source File | Public Types & Key Members |
| --- | --- |
| Types.cs | Vec3 (math, operators, Lerp), SerializeFieldAttribute, KeyCode |
| EngineApi.cs (Core) | Entity, GameBehaviour, Transform, Material (Metallic/Roughness), PhysicsBody, HitResult, AudioChannel, CameraProjectionMode |
| EngineApi.cs (Static) | Input (keys/mouse/axis), Camera (FollowTarget/LookAt), ProceduralAnim, Time, Debug, Audio, Physics.Raycast, Scene |
| EngineApi.cs (ABI v4) | Vehicle (Create/Destroy/SetInputs/Reset/GetTelemetry/SetGear/Step), VehicleTelemetryData, WheelTelemetryData |
| VehicleAnimation.cs | VehicleIndicatorMode, VehiclePartMotion, VehiclePartRig, VehicleVisualController |


### 11.3 Lifecycle & Example Script

Subclass GameBehaviour and override Awake(), Start(), Update(float dt), FixedUpdate(float fixedDt), OnCollisionEnter(Entity), OnTriggerEnter(Entity), and OnDestroy() (guaranteed to run at most once). Exceptions inside managed callbacks are caught and logged without crashing the native engine.

```csharp
using Horizon.Core;

namespace SkyCollectorCS
{
    public class CoinSpinner : GameBehaviour
    {
        [SerializeField] public float SpinSpeed = 115.0f;
        [SerializeField] public int ScoreValue = 100;

        public override void Update(float deltaTime)
        {
            Transform.Rotate(new Vec3(0f, SpinSpeed * deltaTime, 0f));
        }
    }
}
```


### 11.4 Hot-Reload & Validate-Before-Unload

User script DLLs load from memory (MemoryStream) inside a collectible AssemblyLoadContext so files on disk are never locked. During reload, the candidate assembly is loaded and validated before unloading the previous context — failed reloads keep existing scripts running intact while preserving Inspector [SerializeField] values.


## Chapter 12: Vehicle Systems Architecture

Horizon Engine ships a reusable, vehicle-independent suite of automotive C++ libraries and C# ABI v4 bindings. It is not hardcoded around any specific commercial vehicle — any properly structured GLB rig can bind to it. No proprietary vehicle models or recordings are distributed with the engine.


### 12.1 Reusable Subsystem Inventory

| Layer | Repository Headers / Files | Capabilities |
| --- | --- | --- |
| Built-in Vehicle Physics | include/horizon/Physics/VehiclePhysics/ (7 headers) | 120 Hz fixed-timestep 6-DOF sim, spring-damper suspension, anti-roll bars, simplified Pacejka Magic Formula tire, torque curve, FWD/RWD/AWD, auto/manual shifting. |
| Jolt Vehicle Backend | src/Physics/Jolt/JoltVehicle.cpp | Dispatched via --physics jolt using Jolt VehicleConstraint &amp; WheeledVehicleController with multi-surface friction. |
| C# ABI v4 Interface | ScriptInterop.hpp, managed/Horizon.Core/EngineApi.cs | Safe Vehicle static class + VehicleTelemetryData &amp; 4× WheelTelemetryData PODs. |
| Animation &amp; Lighting | Animation/{VehicleAnimation,VehicleLighting}.hpp | Node rigs for steering, wheels, suspension, doors/bonnet/boot, needles; manual/auto headlights, high beam, brake, reverse, indicators, hazards. |
| Vehicle Audio | Audio/VehicleAudio.hpp | Telemetry-driven RPM/throttle/skid/wind/brake controller targeting IAudioBackend. |
| Camera, VFX &amp; HUD | Camera/VehicleCameraController.hpp, VFX/, UI/VehicleHUD.hpp | Chase/Free/Interior cameras, physics-driven smoke/skids/dust/brake-glow/exhaust, classic analog gauges. |

> **STATUS:** All vehicle subsystems are Implemented as reusable C++ libraries &amp; C# ABI v4 and verified by 11 dedicated CTest suites (VehiclePhysicsV390Test, JoltPhysicsTest, JoltRuntimeTest, JoltTractionTest, JoltSuspensionDynamicsTest, VehicleAnimationTest, VehicleLightingTest, VehicleAudioTest, VehicleVfxTest, VehicleHudTest, Phase11AudioAndPhysicsTest).


### 12.2 Zero-Leak Telemetry Flow

Gameplay and visual scripts never compute physics directly. Whether --physics horizon or --physics jolt runs underneath, telemetry flows identically: Physics Step → ScriptVehicleTelemetry POD → Vehicle.GetTelemetry() → VehicleVisualController / Lighting / Audio / VFX / HUD.


## Chapter 13: Procedural World Generation

Horizon Engine includes a deterministic, chunk-streamed procedural world-generation library under include/horizon/WorldGen/ (11 headers). Given the same world seed and ChunkCoord, it produces identical terrain heights, biome classification, road geometry, and prop placements.

*[Vector Diagram: worldgen_pipeline]*

> **STATUS:** Library / C++ Only: Compiled into the core engine and verified by ProceduralWorldTest and MapRegistryAndCityTest. There is currently no dedicated procedural-world authoring tab inside Horizon Studio Editor.


### 13.1 Module Inventory (include/horizon/WorldGen/)

| Header | Core Types | Role |
| --- | --- | --- |
| WorldGenConfig.hpp | BiomeType, RoadType, BiomeAtmosphere, ChunkCoord, DeterministicRng | Seeding, biome/road enums, atmosphere profiles |
| NoiseAndBiomes.hpp | NoiseField | Multi-octave height &amp; biome sampling |
| RoadNetwork.hpp | RoadNetwork, LoopSample | Connected procedural road graph &amp; clearance |
| ChunkGenerator.hpp | ChunkGenerator, ChunkData, PropInstanceData | Builds terrain meshes, roads &amp; prop transforms |
| ProceduralWorldManager.hpp | ProceduralWorldManager, LoadedChunk, WorldStreamingStats | Streams/unloads chunks, Jolt colliders &amp; instancing |
| MapRegistry.hpp | MapRegistry, MapDefinition, MapCategory | Discovers playable maps from config directories |
| CityMapLoader.hpp | CityMapLoader, CityMapStats | Loads static city meshes &amp; collision parity |
| CityAndHorizon / Scenery* / WorldRegions | Tile, City, Kind, Builder, Split | Regional layout &amp; procedural scenery builders |


### 13.2 Memory Hygiene & Engine Reuse

Unloading chunks or switching maps cleanly removes instanced groups, GPU resources, and Jolt static collision bodies without leaking object or texture counts. Streamed vegetation reuses the core renderer's v0.38.0 InstancedGroup, LODGroup, and Gribb–Hartmann Frustum culling.


## Chapter 14: VFX & Environment Systems

Horizon Engine combines core OpenGL 3.3 environment systems (include/horizon/Renderer/EnvironmentSystems.hpp) with reusable physics-driven vehicle VFX (include/horizon/Vfx/VehicleVFX.hpp and VehicleVfxRenderer.hpp).


### 14.1 Core Environment Systems (Implemented)

- Atmospheric Fog (FogSettings): Supports None, Linear, Exp, and Exp2 distance attenuation, exponential height falloff, and sun/horizon color blending.
- Frustum Culling (Frustum): Extracts 6 view-projection planes (Gribb–Hartmann) and tests oriented bounding boxes (Arvo algorithm) before issuing draw calls.
- Multi-Level LOD (LODGroup / LODLevel): Up to 4 levels (kMaxLodLevels = 4) with transition hysteresis, lodBias, and per-level material overrides.
- GPU Instancing (InstancedGroup): Draws large vegetation or prop batches with per-instance transforms and RGB tints, including alpha-cutout shadow support.


### 14.2 Physics-Driven Vehicle VFX (C++ Library)

VehicleVFX.hpp and VehicleVfxRenderer.hpp drive lightweight visual effects directly from real wheel telemetry and SurfaceMaterialType rather than decorative timers:

- Tire smoke scaled by slip ratio, slip angle, and normal load.
- Surface-dependent dust and particulate plumes (asphalt, gravel, grass, dirt).
- Persistent ground skid-mark ribbons aligned to contact normals.
- Brake-glow and exhaust visual cues synchronized to braking heat and engine state.

> **NOTE:** Core Renderer.cpp remains a lean forward OpenGL 3.3 pipeline. Experimental standalone deferred rendering experiments outside the core engine are intentionally kept separate and are not part of the public Horizon Studio renderer.


---

# Part V — Profiling, Deployment & Reference

*Async GPU timers, benchmarks, 39 CTest suites, installers, troubleshooting & licenses*

Part V equips developers and contributors to measure real CPU/GPU performance, execute automated regression tests, package clean MIT-licensed public releases, and diagnose common runtime or build issues quickly.


## Chapter 15: Profiling & Benchmarking

Horizon Engine pairs a real-time Profiler tab inside Horizon Studio with non-blocking OpenGL GPU timers (GpuTimerRing) and reproducible command-line benchmarks (--run-benchmarks).

![Figure 15.1 — Real Horizon Studio 2×2 Profiler &amp; Benchmark dashboard (public v0.37.0 capture on Intel Arc 130T, outer OS edges cropped in memory): live FPS (120.0), CPU frame (8.63 ms), async GPU pass times (Shad 0.07 ms / Main 0.37 ms), RAM working set, skipped binds, and Run Benchmark selector.](assets/profiler_v0370.png)
*Figure 15.1 — Real Horizon Studio 2×2 Profiler &amp; Benchmark dashboard (public v0.37.0 capture on Intel Arc 130T, outer OS edges cropped in memory): live FPS (120.0), CPU frame (8.63 ms), async GPU pass times (Shad 0.07 ms / Main 0.37 ms), RAM working set, skipped binds, and Run Benchmark selector.*


### 15.1 Profiler Metrics (include/horizon/Core/Profiler.hpp)

- History buffer: Rolling window supporting 60, 180, or 360 frames (kMaxHistoryCapacity = 360).
- Async GPU timing (GpuTimerRing): Ring capacity kRingSize = 4 measuring GpuPass::Shadow and GpuPass::Main with non-nested GL_TIME_ELAPSED queries polled via GL_QUERY_RESULT_AVAILABLE (never stalls the GPU).
- Render stats (RenderStats): cpuSubmitMs, gpuShadowMs, gpuMainMs, gpuFrameMs, culledObjects, instancedDrawCalls, lodCounts[4], redundantTexBindsSkipped, redundantVaoBindsSkipped, and droppedPointLights.
- Physics stats (PhysicsStats): totalBodies, broadphaseCandidatePairs vs. allPairsBaseline, narrowphaseTests, collisionsDetected, and stepTimeMs.


### 15.2 Automated CLI Benchmarks (Benchmark.hpp)

Horizon provides five built-in benchmark scenarios: Empty, Locomotive55Mesh, LargeObjectCount, TextureHeavy, and MaterialHeavy. Run them headlessly/automatically and export CSV + JSON reports:

```powershell
.\build\release\Horizon.exe --run-benchmarks out\benchmarks\local_baseline
```


## Chapter 16: Testing, Packaging & Deployment


### 16.1 Running the 39 CTest Suites

CMakeLists.txt registers 39 CTest suites across core, editor, assets, rendering, physics, Jolt, vehicles, audio, scripting, and procedural world generation. Always build the full build directory before executing ctest (building only --target Horizon leaves test binaries unbuilt and reported as Not Run):

```powershell
cmake --build build/release --config Release
ctest --test-dir build/release --output-on-failure

# Subset example: run only Jolt-related suites
ctest --test-dir build/release -R "Jolt" --output-on-failure
```

| Domain | Count | Registered Test Suites |
| --- | --- | --- |
| Core / Editor / Project | 12 | MathTest, CameraTest, ProfilerTest, ProfilerAdvancedTest, StabilityV37Test, ProjectOpenHotfixTest, SceneSerializerTest, SceneStorageTest, EditorStabilityTest, EditorRefinementTest, WorldAndGameTest, ProjectAndSystemsTest |
| Assets / Rendering / VP | 7 | AssetsTest, AssetPipelineTest, MaterialAssetTest, GltfV372Test, RenderingV380Test, EnvV375Test, ViewportInteractionTest |
| Animation &amp; Camera | 2 | AnimationAndCameraV373Test, Phase6CameraAndV05Test |
| Physics / Jolt / Vehicle | 10 | PhysicsTest, VehiclePhysicsV390Test, JoltPhysicsTest, JoltRuntimeTest, JoltTractionTest, JoltSuspensionDynamicsTest, VehicleAnimationTest, VehicleLightingTest, VehicleVfxTest, VehicleHudTest |
| Audio &amp; FMOD | 5 | AudioTest, AudioAndMemoryV374Test, VehicleAudioTest, Phase11AudioAndPhysicsTest, HybridAudioBackendTest |
| Scripting &amp; WorldGen | 3 | ScriptingTest, ProceduralWorldTest, MapRegistryAndCityTest |


### 16.2 Atomic Standalone Game Export (BuildPipeline)

*[Vector Diagram: export_pipeline]*

From the Editor's Build &amp; Export tab, Horizon validates the engine executable, startup scene, configured SCRIPT_ASSEMBLY, and managed/ runtime files, copies everything recursively into a temporary .staging-* directory, writes export_manifest.txt and a space-safe RunGame.bat, and promotes atomically only when zero errors occur.


### 16.3 Public Distribution & Windows Installer

```powershell
# 1. Stage distribution (pass explicit v0.39.2 path)
powershell -ExecutionPolicy Bypass -File scripts/package_game.ps1 -BuildDir build/release_nofmod -OutputDir dist/HorizonEngine-v0.39.2
# Copy THIRD_PARTY_NOTICES.md and ATTRIBUTIONS.md into dist/HorizonEngine-v0.39.2/ if missing

# 2. Compile Inno Setup 6 installer (prints byte size & SHA-256)
powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1 -Version 0.39.2 -OverwriteExisting
```

> **WARNING:** Known Packaging Script Gaps: scripts/package_game.ps1 still defaults to v0.34.2, copies docs/*.md non-recursively, and omits THIRD_PARTY_NOTICES.md / ATTRIBUTIONS.md. tools/generate_installer_assets.ps1 defaults to -Version 0.32.0 — pass -Version 0.39.2 explicitly.


## Chapter 17: Reference, Troubleshooting & Licensing


### 17.1 Exact CLI Reference (src/main.cpp)

| Flag | Arguments | Default / Behavior |
| --- | --- | --- |
| --game | &lt;path.hproj&gt; | Launches standalone game mode (no editor chrome) |
| --project | &lt;path.hproj&gt; | Opens project inside Horizon Studio Editor |
| --scene | &lt;path.hscene&gt; | Loads specified scene file directly |
| --run-benchmarks | &lt;outDir&gt; | Runs all 5 benchmark scenarios &amp; writes CSV/JSON |
| --physics | horizon | jolt | Selects physics backend (runtime default: horizon; invalid value exits 1) |
| --version | (none) | Prints Horizon Engine 0.39.2 and exits 0 |


### 17.2 Version & Format Contract Reference

| Constant | Value | Source Header |
| --- | --- | --- |
| kVersionString | "0.39.2" | include/horizon/Core/Version.hpp |
| kSceneFormatVersion | 2 (reads 1 &amp; 2) | include/horizon/Core/Version.hpp |
| kScriptingAbiVersion | 4 | include/horizon/Core/Version.hpp |
| kAssetRegistryFormatVersion | 2 (reads 1 &amp; 2) | include/horizon/Assets/AssetRegistry.hpp |
| kMaterialAssetFormatVersion | 1 (.hmat) | include/horizon/Scene/MaterialAsset.hpp |


### 17.3 Common Troubleshooting

| Symptom | Cause & Verified Fix |
| --- | --- |
| Missing .NET runtime on launch | Install x64 .NET 8.0+ Runtime (Microsoft.NETCore.App &gt;= 8 + hostfxr.dll). Verify with dotnet --list-runtimes. |
| Bare Horizon.exe Game.hproj ignored | Use --game Game.hproj or --project Game.hproj. |
| C# compile fails / hits csc.dll | Install Visual Studio Build Tools (Roslyn csc.exe), set HORIZON_CSC, or build with dotnet build. |
| Shortcuts stop responding | ImGui text input holds focus; click back inside the Scene Viewport. |
| Point lights seem missing | Check RenderStats::droppedPointLights in Profiler (caps: 4 Medium / 8 High). |
| Rotated Box acts as AABB | Built-in backend uses AABBs; launch with --physics jolt. |
| .ogg audio fails to load | Convert to .wav (portable) or .flac/.m4a/.mp3 (Win32 Media Foundation). |
| CTest shows 37/39 Not Run | Build all targets (cmake --build build/release), not only --target Horizon. |


### 17.4 Licensing, Governance & Third-Party Notices

- Horizon Engine &amp; Studio: MIT License (LICENSE).
- Third-party dependencies: GLFW 3.4, GLAD, Dear ImGui v1.91.9b, cgltf, stb_image, stb_image_write, Jolt Physics v5.7.0 (MIT) — see THIRD_PARTY_NOTICES.md and ATTRIBUTIONS.md.
- Proprietary exclusions: FMOD Studio SDK/binaries are not bundled (HORIZON_ENABLE_FMOD=OFF). Commercial games (e.g., Horizon Drive) are separate and never distributed under the engine's MIT license.
- Governance: See CONTRIBUTING.md, SECURITY.md, and CODE_OF_CONDUCT.md.


### 17.5 Next Edition Scope

Automated API reference generation (Doxygen for C++20 headers and XML documentation comments for Horizon.Core) is intentionally deferred to Phase 4 and is not part of Handbook 2.0.
