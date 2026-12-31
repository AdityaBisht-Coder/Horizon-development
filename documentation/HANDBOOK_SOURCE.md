# Horizon Engine — Official Documentation & Game Development Handbook (v0.39.2)

**Subtitle:** From Your First Project to Your First Game  
**Engine Version:** 0.39.2  
**Publisher:** Horizon Engine  
**License:** MIT License (`LICENSE`)  

---


---

# Part I — Introduction

*Understanding Horizon Engine, game engine fundamentals, and the v0.39.2 architecture.*

This opening part introduces Horizon Engine's philosophy, explains how modern 3D game engines work from first principles, and gives you a complete architectural overview of Horizon Engine v0.39.2 before you install or open the editor.


## Chapter 1: Welcome to Horizon Engine

Horizon Engine is a lightweight, open-source 3D game engine written in modern C++20, rendered with OpenGL 3.3 Core, equipped with the Horizon Studio editor built on Dear ImGui, and powered by genuine .NET 8+ CoreCLR C# scripting.


### 1.1 What Is Horizon Engine and Why Was It Created?

Many commercial game engines have grown into multi-gigabyte platforms designed around high-end workstations, complex account licensing, and steep learning curves. Horizon Engine takes a deliberately different path: it gives students, indie developers, and C++/C# programmers a fast, transparent, approachable 3D engine whose entire architecture fits comfortably in your head—and runs smoothly on modest hardware, including integrated Intel graphics.


### 1.2 Core Philosophy &amp; Design Goals

- Lightweight native core: Zero bloated runtimes or gigabyte editor installations. The packaged v0.39.2 Windows installer is only Windows x64 compressed.
- Low-end &amp; integrated GPU friendly: OpenGL 3.3 Core compatibility and five performance presets (Very Low through Custom with viewport render scale) keep older laptops and integrated GPUs responsive.
- Free and open source: Distributed under the permissive MIT License (LICENSE). There are no paid tiers, seat fees, or royalties.
- Dual-language clarity: Keep engine internals clean, deterministic, and fast in C++20 while letting game developers write gameplay safely in C# through a stable C-ABI v4 boundary.
- Honest engineering: Horizon documents its real capabilities and real limitations openly—no fake features, no silent fallback behavior when loads fail.


### 1.3 What Makes Horizon Different?

| Aspect | Horizon Engine v0.39.2 | Typical Heavyweight Engines |
| --- | --- | --- |
| Download / Installer Size | Windows x64 Inno Setup package (dist/HorizonEngine-0.39.2-Setup.exe) | 2 GB – 40+ GB |
| Graphics Baseline | OpenGL 3.3 Core (integrated GPU friendly) | Often Vulkan / DX12 / high-VRAM GPUs |
| Editor Stack | Immediate-mode Dear ImGui v1.91.9b (fast launch) | Large custom GUI frameworks |
| Gameplay Scripting | Dynamic .NET 8+ CoreCLR hosting (collectible ALC hot-reload) | Custom runtimes or proprietary toolchains |
| Scene &amp; Project Files | Human-readable text formats (.hproj, .hscene, .hmat, .hreg) | Complex binary or deeply nested YAML |
| Licensing | MIT License (100% free &amp; open source) | Revenue shares or tiered seat licenses |


### 1.4 Who Should Use Horizon Engine?

- Complete beginners learning 3D coordinates, transforms, physics, lighting, and scripting without drowning in hundreds of menus.
- Students &amp; educators looking for an inspectable C++20 codebase they can compile, read end-to-end, and modify.
- Indie hobbyists &amp; game jammers prototyping compact 3D arcade, puzzle, obstacle-course, or collectible games.
- Systems programmers exploring OpenGL 3.3 Core PBR rendering, spatial-hash physics, and dynamic CoreCLR hostfxr embedding.


### 1.5 What Kinds of Games Can You Create Today?

Horizon Engine v0.39.2 excels at compact, stylized, or low-to-mid-poly 3D games: obstacle courses, platformers, collectible arena adventures (like the included SkyCollectorCS), simple physics sandboxes, architectural walkthroughs, and interactive prototypes using imported .obj/.gltf/.glb models, .png/.jpg/.bmp/.tga/.ppm textures, reusable .hmat PBR materials, .wav sound effects, and C# gameplay scripts.

> **LIMITATION:** Horizon v0.39.2 is an evolving lightweight engine—not a replacement for AAA pipelines. It does not currently include skeletal animation, terrain sculpting, networked multiplayer, full multi-pass HDR bloom, oriented-box (OBB) physics, or a built-in UI canvas editor. See Chapter 29 for the full list.


## Chapter 2: Understanding Game Engines

If you are new to game development, think of a game engine as the workshop and foundation underneath every game. Instead of rewriting window creation, math, 3D drawing, collision checks, and audio playback from scratch for every project, the engine provides those building blocks so you can focus on what makes your game fun.


### 2.1 The Game Loop

Unlike a normal desktop app that sits idle waiting for a button click, a game continuously updates the world dozens of times per second. Each pass through that cycle is called a frame. Every frame, Horizon executes a predictable sequence: read player input, step physics at a stable fixed interval (1/60 second), run gameplay scripts, render the 3D scene from the camera, draw the editor UI (when in Editor Mode), and present the image to the monitor.

*[Vector Diagram: game_loop]*


### 2.2 Core Building Blocks Explained

| Concept | Plain-English Meaning | In Horizon Engine v0.39.2 |
| --- | --- | --- |
| Rendering | Turning 3D math, meshes, textures, and lights into pixels on your screen. | OpenGL 3.3 Core Renderer with Cook-Torrance GGX PBR, shadows, skybox, and ACES tone mapping. |
| Scene &amp; Entities | A level or screen filled with named objects (players, floors, coins, lights). | World owns GameObject entities identified by unique uint64_t IDs. |
| Components | Reusable capabilities attached to an entity (position, shape, physics, sound, script). | Transform, Mesh, Material, Light, PhysicsBody, AudioSource, and ScriptComponent[]. |
| Physics | Gravity, falling, bouncing, solid collisions, trigger zones, and raycasts. | PhysicsWorld with spatial-hash grid broadphase, Box/Sphere/Capsule colliders, layers, and masks. |
| Audio | Sound effects, background music, and UI clicks. | AudioEngine using built-in procedural tones and .wav files across SFX, Music, and UI channels. |
| Input | Detecting keys pressed, held, or released and mouse movement. | GLFW-backed Input, InputMap actions/axes, and C# Input.GetKey*. |
| Scripting | Custom rules written by you (score, win condition, enemy patrol, jumping). | C# classes deriving from Horizon.Core.GameBehaviour executed on .NET 8+ CoreCLR. |
| Assets | External files like 3D models, textures, and sound clips. | AssetRegistry (.hreg) with stable GUIDs + project-relative paths managed by AssetManager. |


### 2.3 Editor vs. Standalone Runtime

When you open Horizon.exe normally, it launches Horizon Studio—the visual editor with sidebars, scene hierarchy, inspector, gizmos, asset browser, and console. When you launch with --game &lt;project.hproj&gt; (or run an exported game), the exact same executable runs in Standalone Runtime Mode: editor chrome disappears, the full window renders your 3D world, and your startup scene and C# scripts run immediately.

> **TIP:** Because the editor and standalone runtime share the same C++20 core, pressing F5 (Play Mode) inside Horizon Studio runs your game against the exact same physics, audio, rendering, and CoreCLR scripting code used in exported builds. Returning from Play Mode restores a deep clone of your pre-play editor world.


## Chapter 3: Horizon Engine at a Glance

Horizon Engine v0.39.2 combines a compact native C++20 core with a cleanly isolated managed .NET CoreCLR hosting layer. Understanding how these modules fit together will help you navigate both the editor and the source repository.

*[Vector Diagram: architecture]*


### 3.1 Technology Stack

| Layer | Technology | Version / Details |
| --- | --- | --- |
| Native Language | C++20 (MSVC `/W4`, extensions off) | Standardized modular headers under include/horizon/ |
| Build System | CMake + NMake Makefiles | CMake 3.20+, separate build/development/ &amp; build/release/ |
| Graphics API | OpenGL 3.3 Core (via bundled GLAD) | Compatible with older and integrated GPUs |
| Windowing &amp; Input | GLFW | v3.4 (fetched via CMake FetchContent) |
| Editor UI | Dear ImGui | v1.91.9b (master branch; persistent split-pane IDE) |
| Audio Backend | Windows Multimedia (winmm) | Headless mode available for automated tests |
| Scripting Runtime | .NET 8+ CoreCLR (dynamic hostfxr) | Targets net8.0 with rollForward: LatestMajor |
| Scripting Compiler | Roslyn csc.exe / .NET SDK | 4-tier discovery (explicit → env → VS → SDK) |
| Installer | Inno Setup 6 | v6.7.3 (dist/HorizonEngine-0.39.2-Setup.exe) |


### 3.2 Major Subsystems

- Core (src/Core/): Engine (explicit EngineInitStage lifecycle &amp; reverse-order shutdown), Logger, Profiler (FPS, frame history, render stats, dropped point lights), and Version.hpp (single source of truth).
- Editor (src/Editor/): Editor, EditorTheme (Graphite/Charcoal/Antique Brass/Warm Silver), EditorHistory (pre-edit undo/redo transactions, max 48 snapshots), and ViewportInteraction (ray unprojection, Möller–Trumbore picking, gizmo hit-testing &amp; priority state machine).
- Renderer (src/Renderer/): Renderer, Shader, Framebuffer (validated resize &amp; error logging), Texture (hardened BMP/TGA/PPM decoders &amp; procedural textures), and GraphicsSettings.
- Scene (src/Scene/): World (with entity tombstone IDs), GameObject, Transform, Mesh, Material, Light, PhysicsBody, AudioSource, ScriptComponent, Prefab, SceneSerializer (atomic save), and SceneStorage.
- Physics (src/Physics/): PhysicsWorld with spatial-hash grid broadphase, Box/Sphere/Capsule narrowphase, collision layers/masks, exact raycast() and overlapSphere(), and PhysicsStats.
- Audio (src/Audio/): AudioEngine with WAV loader, built-in synthesized tones, and SFX/Music/UI channel volume &amp; mute.
- Assets (src/Assets/): ObjLoader, AssetRegistry (.hreg GUID manifest), PathResolver, and AssetManager (generation-based texture invalidation &amp; reimport).
- Scripting (src/Scripting/ &amp; managed/): DotNetHost, ScriptCompiler, ScriptEngine, ScriptInterop.hpp (C-ABI v4 with static_assert checks), Horizon.Core.dll, and Horizon.Runtime.dll.
- Project &amp; Build (src/Project/): ProjectManager (.hproj templates) and BuildPipeline (profile-aware atomic staged standalone export).


### 3.3 Reliability &amp; Verification Baseline (v0.39.2)

Version 0.39.2 delivers transactional project opening with rollback on missing/corrupted startup scenes, atomic .hproj and editor_layout.ini saves, synced .hmat material undo/redo, async OpenGL 3.3 GL_TIME_ELAPSED GPU profiling, 5 reproducible benchmark scenarios, 5 persisted performance presets, and the 3-pane Asset Browser. Every automated test suite (19/19 CTest targets, including MaterialAssetTest, ProfilerAdvancedTest, StabilityV37Test, and ProjectOpenHotfixTest) passes in both Release and Debug builds at MSVC /W4 with zero warnings.


---

# Part II — Installation and Setup

*System requirements, guided Windows installation, .NET runtime detection, and installed files.*

This part walks you through verifying your PC's compatibility, installing Horizon Engine v0.39.2 using the official Windows Setup Wizard, understanding the required .NET Runtime versus optional C# compiler tooling, and navigating the installed folder layout.


## Chapter 4: System Requirements

Before installing Horizon Engine, check whether your computer meets the verified minimum requirements. Horizon is designed to stay lightweight and run comfortably on everyday Windows laptops and integrated graphics.


### 4.1 Verified Minimum Requirements

| Component | Verified Requirement | Notes |
| --- | --- | --- |
| Operating System | Windows 10 or Windows 11 (64-bit / x64) | Enforced by installer (MinVersion=10.0, x64compatible). |
| Graphics API / GPU | OpenGL 3.3 Core compatible GPU | Works on integrated Intel UHD/HD Graphics and discrete GPUs. Use the Low preset for oldest hardware. |
| C# Runtime Dependency | .NET 8.0 (x64) Runtime or newer major (.NET 9 / 10) | Must include Microsoft.NETCore.App and hostfxr.dll. Matches Horizon.runtimeconfig.json (rollForward: LatestMajor). |
| Installer Disk Space | ~10 MB for engine files (Windows x64 installer) | Extra space needed for your own projects, models, textures, and exported games. |


### 4.2 Recommended Specifications (General Guidance)

The repository does not enforce strict hardware benchmark cutoffs for CPU or RAM. As practical guidance for comfortable 3D editing and C# script compilation:

- RAM: 4 GB+ for editing small scenes; 8 GB+ recommended when running an IDE (VS Code / Visual Studio) alongside Horizon Studio.
- CPU: Any modern 64-bit dual-core or quad-core processor.
- GPU: Integrated graphics supporting OpenGL 3.3 Core for Low/Medium presets; dedicated GPU recommended for High (2048×2048 shadows + Soft Glow + 8 point lights).
- Display: 1280×720 or higher (matches default window launch size in src/main.cpp).


### 4.3 Runtime vs. Compiler Requirements (Important Distinction)

> **NOTE:** You do NOT need the full .NET SDK just to run Horizon Studio or play exported games. Only the .NET 8+ Runtime (x64) is required for hosting C# scripts. A C# compiler (Visual Studio Build Tools Roslyn csc.exe or the .NET 8+ SDK) is only required if you compile new C# scripts or build Horizon Engine from C++ source.


### 4.4 Verifying Your .NET Runtime

You can check which .NET runtimes are installed on your PC in PowerShell or Command Prompt:

```powershell
dotnet --list-runtimes
# Look for: Microsoft.NETCore.App 8.x.x (or 9.x.x / 10.x.x)
```


## Chapter 5: Installing Horizon Engine

The recommended way to install Horizon Engine v0.39.2 on Windows is the official Inno Setup wizard: HorizonEngine-0.39.2-Setup.exe (Windows x64, SHA-256 verified at build time).


### 5.1 Obtaining or Building the Installer

If you received a compiled release build, run HorizonEngine-0.39.2-Setup.exe directly. If you are building from the development repository with Inno Setup 6 installed, run:

```powershell
powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1
```


### 5.2 Step-by-Step Installation Wizard

1. .NET Runtime Check (Automatic at Startup): Before showing the wizard, Setup checks HKLM64\SOFTWARE\dotnet\Setup\InstalledVersions\x64\sharedhost, %DOTNET_ROOT%, and C:\Program Files\dotnet for a compatible Microsoft.NETCore.App (major version ≥ 8) plus hostfxr.dll. If missing, Setup explains the difference between Runtime and SDK, offers to open Microsoft's official .NET 8.0 download page (https://dotnet.microsoft.com/en-us/download/dotnet/8.0), and exits cleanly without modifying your system.
2. Welcome Page: Displays Horizon Engine v0.39.2 branding and confirms that user projects (such as Documents\Horizon Projects) are never deleted during upgrades or uninstalls.
3. License Agreement: Displays the actual repository MIT License (LICENSE). You must accept the agreement to continue.
4. Installation Directory: Defaults to C:\Program Files\Horizon Engine. Paths containing spaces are fully supported. To protect your data, Setup blocks installation into an unrelated non-empty directory that does not already contain Horizon.exe.
5. Component Selection: Choose between Full installation (recommended), Minimal installation (Core only), or Custom: Core (required), Example Projects (optional, includes SkyCollectorCS), and Documentation (optional).
6. Start Menu Folder: Defaults to Horizon Engine. Creates shortcuts for Horizon Studio, SkyCollectorCS Example Game (if selected), Documentation (if selected), and Uninstall Horizon Engine.
7. Additional Tasks: Optional unchecked checkboxes to (a) create a Desktop shortcut for Horizon Studio and (b) associate .hproj files with Horizon Engine (opens standalone Play Game mode via Horizon.exe --game "%1").
8. Ready to Install &amp; Progress: Reviews your selections, detected .NET Runtime version, and any previous Horizon installation found. All install steps are logged to %TEMP%\Setup Log *.txt (SetupLogging=yes).
9. Completion Page: Keep Launch Horizon Studio checked and click Finish to open the editor for the first time.

> **TIP:** Because the local development installer is not Authenticode code-signed, Windows SmartScreen may show an "Unknown publisher" warning. Verify the SHA-256 hash or build the installer directly from source via tools/build_installer.ps1.


### 5.3 Upgrading, Repairing &amp; Uninstalling

- Upgrading: Running a newer installer detects the previous version via Windows Uninstall metadata (AppId {8E6F2B91-4C3A-4D17-9F52-7C8A1D3E5B40}) and prompts to upgrade while preserving user projects.
- Repairing / Reinstalling: Running the same version (0.39.2) prompts to repair/reinstall cleanly. Running instances of Horizon.exe are detected automatically via CloseApplications=yes.
- Uninstalling: Use Settings → Apps → Installed apps, Control Panel, or the Start Menu Uninstall Horizon Engine shortcut. All installed engine files, shortcuts, registry keys, and optional .hproj associations are removed. User projects are preserved. If editor_layout.ini exists in the install folder during interactive uninstall, you are asked whether to remove it (default: keep).

> **WARNING:** Full transactional rollback if Setup is forcefully killed mid-copy is not implemented beyond Inno Setup's default handling and setup logs. Always let Setup complete or cancel normally.


## Chapter 6: Understanding the Installation Directory

After completing a Full installation, your Horizon Engine directory contains a clean, minimal set of runtime binaries, managed assemblies, optional examples, and documentation—with zero stray build caches, object files, or developer test binaries.

```text
Horizon Engine\
├── Horizon.exe                     # Main executable (Editor + Standalone Runtime)
├── RunEditor.bat                   # Convenience launcher for Horizon Studio
├── RunSkyCollectorCS.bat           # (Optional) Launches SkyCollectorCS example game
├── LICENSE                         # MIT License text
├── README.md                       # (Optional) Project overview & quick start
├── CHANGELOG.md                    # (Optional) Release history (v0.13.0 -> v0.39.2)
├── BUILDING.md                     # (Optional) Building from C++20 source
├── unins000.exe / unins000.dat     # Inno Setup uninstaller & manifest
├── managed\                        # Required .NET CoreCLR managed assemblies
│   ├── Horizon.Core.dll            # Public safe C# scripting SDK
│   ├── Horizon.Runtime.dll         # Collectible ALC host & exception barrier
│   └── Horizon.runtimeconfig.json  # net8.0 + rollForward: LatestMajor config
├── scripts\                        # (Optional) Compiled example game script DLL
│   └── SkyCollectorCS.Scripts.dll
├── examples\                       # (Optional) Reference project source
│   └── SkyCollectorCS\
│       ├── SkyCollectorCS.hproj
│       ├── sky_collector_cs.hscene
│       ├── CoinSpinner.cs
│       ├── GameManager.cs
│       ├── HazardPatrol.cs
│       └── PlayerController.cs
└── docs\                           # (Optional) Markdown documentation guides
    ├── EDITOR_GUIDE.md
    ├── INSTALLATION.md
    ├── PROJECTS_AND_EXPORT.md
    ├── RENDERING_AND_PHYSICS.md
    ├── ROADMAP.md
    └── SCRIPTING_SDK.md
```


### 6.1 Where Should Your Own Projects Live?

Do not store your personal game projects inside C:\Program Files\Horizon Engine. Program Files is read-only for standard users and belongs strictly to installed engine binaries. Save your projects in a user-owned folder such as Documents\Horizon Projects\&lt;YourGame&gt;.

> **TIP:** Keeping projects outside the installation directory guarantees that upgrading, repairing, or uninstalling Horizon Engine will never touch your scenes, models, textures, or C# scripts.


---

# Part III — Learning the Editor

*Mastering Horizon Studio, creating projects, organizing scenes, inspecting components, and manipulating objects.*

Horizon Studio is your creative workspace. Built with Dear ImGui and styled in Horizon's signature Graphite (#16171A), Dark Charcoal (#1F2126), Antique Brass (#C59B4E), and Warm Silver (#C8C4BC) theme, it keeps every essential tool visible without visual clutter.


## Chapter 7: First Look at Horizon Studio

When you launch Horizon.exe without command-line flags, Horizon Studio opens directly into a clean split-pane IDE layout. Your preferred panel sizes, active bottom tab, visibility toggles, and snapping settings persist automatically in editor_layout.ini.

> **NOTE:** Horizon v0.39.2 ships with Dear ImGui v1.91.9b (standard master branch), which does not include the optional docking branch. Instead, Horizon provides interactive 5 px resizable splitters with antique-brass hover highlights, minimum viewport protection, and atomically saved versioned editor_layout.ini (HORIZON_LAYOUT 1) persistence.


### 7.1 Every Panel and Control

| UI Region | Exact Menus / Controls | Purpose |
| --- | --- | --- |
| Main Menu Bar | File, Edit, Create, Play, Build, View, Help | Project/scene management, undo/redo, object creation, Play Mode, C# .csproj generation, panel toggles, About dialog. |
| Top Toolbar | New, Save, Undo, Redo | Select/Move/Rotate/Scale | Global/Local | Snap, SnapCfg | Focus, Reset | Scene/Game | Persp/Ortho | PLAY (F5) | Export | Fast one-click access to transform tools, snapping increments, camera framing, live gameplay testing, and standalone exporting. |
| Left Sidebar (Hierarchy) | + Cube, + Sphere, + Light, + Empty, search box (Ctrl+F), recursive tree nodes, drag-and-drop parenting, Scene Root bar, inline F2 rename, Shift+Click range select, Saved Scenes list | Organize parent–child scene hierarchies with cycle prevention, search breadcrumbs, multi-select, and prefab creation. |
| Central 3D Viewport | Offscreen OpenGL 3.3 FBO, ray-based object picking, antique brass selection boxes, 3D Move/Rotate/Scale gizmos, Asset Browser drop target | Navigate via RMB orbit / MMB pan / wheel zoom, click to select, drag gizmos, and drop models, textures, or prefabs directly into the scene. |
| Right Sidebar (Inspector) | Parent readout/Unparent, multi-object mixed-value Transform &amp; Material delta editing, Reset/Remove buttons, Light, Physics, Audio Source, C# Scripts | Edit single or multiple selected objects with pre-edit undo transactions and dirty-state tracking. |
| Bottom Drawer (7 Tabs) | Assets, Console, Profiler, C# Scripting, Build &amp; Export, Graphics &amp; Lighting, Materials | Browse/preview assets, view logs, monitor async GPU timings &amp; run 5 benchmarks, manage C# DLLs, export games, adjust 5 quality presets, and edit reusable .hmat PBR materials with a live OpenGL FBO preview. |
| Status Bar | Version, scene name + * dirty flag, undo count, selected count, FPS, status message | At-a-glance health and unsaved-changes awareness. |


### 7.2 Protection Against Unsaved Changes &amp; Load Errors

- Dirty-state tracking: Every serialized edit (Transform, Name, Tag, Visibility, Mesh, Material, Light, Physics, Audio, Scripts) appends * next to the scene name in the status bar.
- Unsaved Changes Modal: Switching scenes, clicking New, loading the demo scene, creating a new project, or pressing ESC when dirty opens a Save &amp; Continue / Don't Save / Cancel dialog.
- Load Error Popup &amp; Transactional Project Open (v0.39.2): If a project configuration (.hproj) or its startup scene fails to load (missing or corrupted), ProjectManager::openProjectTransactional() rolls back completely, returns false, preserves the exact error message in the Welcome Screen and Load Error modal, refuses to overwrite the asset registry, never falls back to the demo scene, and leaves any previously open project intact.


## Chapter 8: Creating Your First Project

A Project bundles your configuration (.hproj), startup scene, assets, scripts, prefabs, and asset registry (asset_registry.hreg) inside a single portable folder.


### 8.1 Step-by-Step: Creating a Project

1. Launch Horizon Studio from the Start Menu or Horizon.exe.
2. Open File → New Project... from the main menu bar.
3. Enter a Name (for example, MyFirstGame) and a parent Location outside Program Files (for example, C:\Users\&lt;You&gt;\Documents\Horizon Projects).
4. Select one of the two verified starter templates: Empty 3D (PBR) (creates a SunLight, grid Ground, and metallic BrassCube) or Sky Collector (C#) (copies the playable demo scene and generates scripts/GameController.cs).
5. Click Create Project. Horizon creates the folders, saves &lt;Name&gt;.hproj, saves scenes/main.hscene, initializes asset_registry.hreg, scans assets/, and opens the new scene automatically.


### 8.2 Generated Project Directory Structure

```text
MyFirstGame\
├── MyFirstGame.hproj         # Project manifest (HORIZON_PROJECT 1)
├── asset_registry.hreg       # Stable GUID asset registry (auto-managed)
├── assets\                   # Models (.obj/.gltf/.glb), textures (.png/.jpg/.bmp/.tga/.ppm), audio (.wav)
├── scenes\
│   └── main.hscene           # Startup scene (HORIZON_SCENE 2)
├── scripts\                  # C# source files & compiled *.Scripts.dll
└── prefabs\                  # Reusable .hprefab templates
```


### 8.3 Saving and Reopening Projects

Press Ctrl+S (or File → Save Scene) to save changes to your active .hscene. ProjectManager::save() and SceneSerializer::save() write atomically via flushed temporary files and OS rename. Reopen projects directly into Horizon Studio via the Welcome Screen (Recent Projects + native Windows .hproj picker) or --project &lt;path.hproj&gt;, or directly into playable standalone mode via --game &lt;path.hproj&gt;. Switching projects cleanly resets stale asset caches, undo history, selections, Material Editor state, and benchmark state.


## Chapter 9: Understanding Scenes and Entities

Every playable area, level, or prototype in Horizon Engine is stored in a Scene (.hscene). Inside a scene, a World container owns a list of Entities (GameObject instances).

*[Vector Diagram: entity_component]*


### 9.1 Entities and Stable Lifetime IDs

Every GameObject has a unique 64-bit unsigned integer ID (uint64_t) assigned by World. Starting in v0.31.0, when an entity is removed, its ID is added to a destroyedIds tombstone set. Newly created objects never reuse a destroyed entity's ID—preventing C# scripts from accidentally reading or modifying the wrong object through a stale handle.


### 9.2 Parent–Child Relationships

Horizon supports hierarchical parenting via parentId. Child transforms are evaluated relative to their parent using World::getWorldModelMatrix() (up to a safe depth limit of 32 to prevent cycles). Deleting a parent automatically unparents its children (parentId = 0) rather than deleting or corrupting them.

*[Vector Diagram: scene_hierarchy]*


### 9.3 Working in the Hierarchy Panel

- Create: Use + Cube, + Sphere, + Light, or Create menu (Cube, Plane, Sphere, Cylinder, Pyramid, Point Light, Empty Object).
- Select &amp; Multi-Select: Left-click an object to select it. Hold Ctrl+Click to select multiple objects (shows mixed-value notice and bulk Show All / Hide All in the Inspector).
- Search: Type in the Hierarchy search field to filter objects by name or tag in real time.
- Context Menu (Right-Click): Duplicate, Delete, Focus Camera, or Save as Prefab (writes a reusable .hprefab file).
- Saved Scenes List: Click Refresh to browse and switch between .hscene files inside the project folder.


### 9.4 Scene Portability

SceneSerializer::save() writes scenes atomically via a temporary file and OS rename so a crash never corrupts your saved scene. When a projectRoot is provided, custom .obj model paths are saved relative to the project folder. On load, legacy absolute paths inside the project root are safely migrated to relative paths—and missing assets log an error rather than crashing.


## Chapter 10: Understanding the Inspector

The Inspector (right sidebar) displays and edits every component attached to the currently selected GameObject. All edits capture pre-edit undo snapshots and immediately mark the scene dirty (*).

| Section | Editable Properties | Practical Usage |
| --- | --- | --- |
| Identity | ID (read-only), Visible, Name, Tag | Tags such as player, coin, and hazard let C# scripts find entities via Scene.FindByTag or detect trigger types. |
| Transform | Position (X,Y,Z), Rotation (Euler deg), Scale (X,Y,Z), Reset Transform | Drag sliders commit one undo entry per drag. Honors grid/angle snapping when enabled. |
| Mesh | Primitive selector (None, Cube, Plane, Sphere, Cylinder, Pyramid) or imported OBJ | Set to None for invisible managers, lights, or pure trigger volumes. |
| PBR Material | Color (albedo), usePBR, metallic, roughness, ao, emissiveColor, emissiveIntensity, alpha, transparent, map slots (albedoMap, normalMap, metallicMap, roughnessMap) | Controls surface look under the Cook-Torrance GGX PBR shader. Built-in textures include white, checker, grid, metal_brushed, stone, and flat_normal. |
| Light | enabled, type (Directional / Point), color, intensity, range, direction | Place one Directional sun light plus up to 8 active Point lights (excess reported in Profiler). |
| Physics | enabled, type (Static/Dynamic/Kinematic), shape (Box/Sphere/Capsule), mass, gravityScale, restitution, friction, isTrigger, isCharacterController, radius, height, layer readout | Enable on floors (Static), players (Dynamic), patrolling hazards (Kinematic), and pickups (isTrigger). |
| Audio Source | enabled, clipName, volume, pitch, loop, playOnStart, Preview button | Attach built-in tones (click, jump, coin, hit, win, lose) or dropped .wav clips. |
| C# Scripts | Attach/remove scripts, enable checkbox, live editable [SerializeField] fields (float, int, bool, string, Vec3) | Fields sync automatically with the managed assembly and survive hot-reloads and HORIZON_SCENE 2 saves. |

> **NOTE:** Camera Component: Horizon Studio uses a single built-in Camera managed by Engine (toggle Persp/Ortho in the toolbar) rather than a separate attachable Camera component in the Inspector.


## Chapter 11: Viewport Navigation and Manipulation

Navigating smoothly in 3D space, picking objects directly, and transforming selections cleanly are the core daily skills in Horizon Studio. Below is the complete v0.32.0 viewport interaction system.


### 11.1 Viewport Camera Controls

Hovering the mouse over the 3D viewport never rotates the camera. Camera navigation uses explicit button-held gestures managed by the ViewportInteractionMode priority state machine:

| Input | Behaviour | Implementation |
| --- | --- | --- |
| RMB + drag | Camera orbit around pivot (clamped [-89°, +89°], never flips) | Camera::orbit() |
| MMB + drag | Camera pan along view plane (scaled with distance) | Camera::pan() |
| Mouse wheel | Smooth exponential zoom toward/away from pivot (or orthoSize in Ortho) | Camera::zoomToPivot() |
| F | Focus selected object bounds (falls back to scene bounds when nothing selected) | Camera::focusOnBounds() |
| Home | Reset scene view to default camera pose | Camera::resetSceneView() |
| Left-click object | Select visible object via ray picking (empty space clears selection) | pickSceneEntity() |
| Ctrl + left-click | Toggle object in multi-selection (synchronized with Hierarchy &amp; Inspector) | Editor::applyViewportSelection() |
| Escape | Cancel active transformation (restores pre-drag transforms without undo entry) | cancelTransaction() |

An optional legacy free-fly mode remains accessible via Tab (using WASD/EQ + mouse capture). Configurable orbit, pan, zoom sensitivities and zoom distance limits protect against sudden jumps or camera flipping.


### 11.2 Ray-Based Object Picking

When you left-click in Scene View (outside any gizmo handle), Horizon converts the cursor position into normalized device coordinates (NDC) and unprojects an exact world-space ray using Gauss-Jordan 4×4 matrix inversion—supporting both Perspective and Orthographic projections and resized/offset viewports.

- Broadphase &amp; Exact Hit Test: Each visible entity's transformed world-AABB filters candidates, followed by double-sided Möller–Trumbore ray-vs-triangle intersection against the actual scene mesh geometry.
- Meshless Lights: Enabled lights without meshes expose a selectable 0.35 m proxy sphere so directional and point lights remain easy to click.
- Selection Safety: Gizmo handles always take priority over object picking. Hidden and destroyed entities are ignored, and deleting an entity prunes it automatically from selection.


### 11.3 Interactive 3D Transform Gizmos (Move, Rotate, Scale)

Switch tools from the viewport toolbar: Select, Move, Rotate, and Scale. Gizmos render on top with depth testing disabled, scale dynamically with camera distance, brighten on hover, and highlight the active axis in warm gold:

- Move Tool: Red (X), green (Y), and blue (Z) shafts with 4-fin arrowhead cones. Dragging an axis constrains translation cleanly along that axis.
- Rotate Tool: Full 48-segment red (X), green (Y), and blue (Z) 3D rotation rings using ring-tangent projection math for smooth continuous rotation.
- Scale Tool: X/Y/Z shafts with 3D end-cube handles plus an Antique Brass center Uniform scale handle (or hold Shift while dragging). Scale is clamped safely to &gt;= 0.05.
- Local vs. Global Modes: The toolbar toggle aligns both the rendered gizmo axes and drag math to world coordinates (Global) or the selected object's rotation (Local).
- Snapping (Snap &amp; SnapCfg): Optional configurable increments persisted in editor_layout.ini. Defaults: Translation 0.5 units, Rotation 15°, Scale 0.1.


### 11.4 Multi-Object Transforms, Priority &amp; Undo/Redo

- Interaction Priority: Strict state machine order — GizmoDrag &gt; CameraOrbit/CameraPan &gt; ObjectPick &gt; Editor UI. Releasing the mouse button finishes the drag cleanly even if the cursor leaves the viewport.
- Multi-Object Support: Dragging a gizmo transforms all currently selected entities together and commits exactly one EditorHistory undo entry upon mouse release. Pressing Escape mid-drag restores every object's original transform without recording an undo entry.
- Keyboard Safety: Shortcuts (Ctrl+S, Ctrl+Z, Ctrl+Y, Ctrl+D, Delete, F, Home, F5, Escape) respect ImGui::GetIO().WantCaptureKeyboard || WantTextInput so typing inside Inspector or search boxes never triggers accidental viewport commands.

> **NOTE:** EditorHistory retains up to 48 full-world snapshots per session. Since v0.37.0, reusable .hmat edits attach a MaterialUndoPatch sidecar so Undo and Redo restore World, AssetManager cache, live FBO preview, and the .hmat file on disk together. Viewport math, ray picking, gizmo hit-testing, snapping, cancel transactions, and priority rules are verified headlessly in ViewportInteractionTest.


---

# Part IV — Core Game Development

*Transforms, PBR materials, lighting, spatial-grid physics, audio channels, input mapping, and the asset pipeline.*

Now that you know your way around Horizon Studio, this part teaches the core runtime systems that power every 3D game: coordinate math, physically based rendering, shadows, collision physics, sound, input actions, and project-relative asset management.


## Chapter 12: Understanding the Transform System

Every GameObject has a Transform component describing where it sits in 3D space (Position), how it is turned (Rotation), and how large it is (Scale).

*[Vector Diagram: transform_axes]*


### 12.1 Right-Handed Coordinate Convention

- +X (Red): Points to the right.
- +Y (Green): Points straight up (gravity acts along -Y, default (0, -14, 0)).
- +Z (Blue): Points out of the screen toward the viewer; -Z is the default camera forward direction.


### 12.2 Position, Rotation &amp; Scale Examples

- Arena Floor: Position (0, -0.5, 0), Scale (18, 1, 18) creates a wide flat slab whose top surface lies exactly at y = 0.0.
- Floating Coin: Position (0, 0.9, 1.5), Scale (0.65, 0.65, 0.65) hovers cleanly above the ground; rotating Y every frame makes it spin like a classic pickup.
- Global vs. Local Space: In Global mode, gizmo axes stay aligned with world X/Y/Z. In Local mode, axes rotate with the object's own orientation.

> **TIP:** Keep collider scales positive (minimum 0.01 enforced in the Inspector). Remember that Horizon's Box physics collider is axis-aligned (AABB)—it scales with your object, but does not rotate its collision box.


## Chapter 13: Materials and Rendering

Horizon Engine v0.39.2 uses an OpenGL 3.3 Core renderer featuring a Cook-Torrance GGX Physically Based Rendering (PBR) shader, reusable .hmat material assets with live isolated FBO preview, PNG/JPEG/BMP/TGA/PPM textures, depth-only shadows, a gradient skybox, ACES filmic tone mapping, async GL_TIME_ELAPSED GPU timing, GL state caching, and alpha-blended transparency.

*[Vector Diagram: rendering_pipeline]*


### 13.1 PBR Material Workflow

Physically based materials describe how light reacts with a surface using intuitive real-world properties instead of guesswork:

| Property | Range | Effect on Surface |
| --- | --- | --- |
| color / albedoMap | RGB 0–1 / Texture | Base surface color without baked shadows (e.g., brass (0.77, 0.61, 0.31)). |
| metallic / metallicMap | 0.0 – 1.0 | 0.0 = dielectric (stone, wood, plastic); 1.0 = raw metal (brass, steel, gold). |
| roughness / roughnessMap | 0.0 – 1.0 | 0.0 = mirror-smooth sharp highlights; 1.0 = matte diffuse scattering. |
| normalMap | Texture | Screen-space dFdx/dFdy tangent-free normal perturbation for fine surface detail. |
| ao | 0.0 – 1.0 | Ambient occlusion multiplier darkening crevices. |
| emissiveColor / Intensity | RGB / ≥ 0 | Self-illumination glow (great for coins, beacons, and hazards). |
| alpha / transparent | 0.0 – 1.0 / bool | Draws in the back-to-front sorted transparency pass with alpha blending. |


### 13.2 Quality Presets (Very Low / Low / Medium / High / Custom)

| Preset | Lighting / PBR | Shadows | Max Lights | Render Scale / Sky / Glow |
| --- | --- | --- | --- | --- |
| Very Low | Unlit fast path | Off | 0 | 0.65× / Off / Off |
| Low (Integrated GPU) | Simple lit (no PBR) | Off | 2 | 0.85× / Off / Off |
| Medium (Default) | Cook-Torrance PBR | 1024×1024 PCF | 4 | 1.00× / On / Off |
| High | Cook-Torrance PBR | 2048×2048 PCF | 8 | 1.00× / On / Soft Glow |
| Custom | User-configured | User-configured | 0–8 | 0.50×–1.00× (persisted) |

> **LIMITATION:** Honest Bloom Note: In v0.39.2, the optional Soft Glow toggle applies a lightweight single-pass bright-threshold lift inside the PBR fragment shader. It is not a multi-pass HDR separable Gaussian blur bloom pipeline.


## Chapter 14: Lighting

Good lighting gives a 3D scene depth, mood, and clear visual readability—making platforms, collectibles, and hazards stand out instantly.


### 14.1 Supported Light Types

- Directional Light: Models an infinitely distant light source like the sun. Defined by direction (default (-0.4, -1.0, -0.3)), color, and intensity. Casts real depth-only shadows when enableShadows is on.
- Point Light: Radiates light outward in all directions from its Transform.position, attenuated smoothly by range (default 14.0). Ideal for torches, glowing collectibles, and room fixtures.
- Ambient Scene Lighting: Configured on World::getLightingSettings() (ambientColor and ambientIntensity) and saved in the AMBIENT line of .hscene files.


### 14.2 Shadow Mapping Improvements (v0.31.0)

Directional shadows use a 3×3 PCF soft sampling kernel and slope-scaled bias to reduce shadow acne. In v0.31.0, the shadow camera focuses dynamically on the camera's forward view and applies texel snapping to reduce shimmering as you fly or move across scenes away from the world origin.


### 14.3 Point Light Cap &amp; Profiler Warning

> **LIMITATION:** Horizon supports a maximum of 8 active point lights simultaneously (GraphicsSettings::maxPointLights: 0 on Low, 4 on Medium, 8 on High). Excess enabled point lights are never silently hidden—they are counted in RenderStats::droppedPointLights and displayed in the Profiler tab so you can optimize or raise your preset.


## Chapter 15: Physics

Horizon Engine includes a lightweight, deterministic PhysicsWorld designed specifically for compact 3D games and integrated GPUs—complete with fixed timestep accumulation, a spatial-hash broadphase, solid collision resolution, triggers, layers, raycasting, and sphere overlaps.


### 15.1 Body Types &amp; Collider Shapes

| Category | Options | Behavior |
| --- | --- | --- |
| BodyType | Static, Dynamic, Kinematic | Static never moves (floors, walls). Dynamic reacts to gravity and impulses (player, crates). Kinematic moves via scripts without gravity (patrolling hazards). |
| ColliderShape | Box, Sphere, Capsule | Full pairwise narrowphase detection and Minimum Translation Vector (MTV) resolution, including improved Capsule-vs-Box closest-point checks. |
| isTrigger | true / false | Detects overlap and fires OnTriggerEnter without pushing objects apart—ideal for coins, checkpoints, and damage zones. |


### 15.2 Spatial-Hash Grid Broadphase (v0.31.0)

Older versions compared every body against every other body (O(n²)). Starting in v0.31.0, PhysicsWorld groups bodies into a uniform spatial-hash grid (default cell size 4.0, configurable via setBroadphaseCellSize()), deduplicates candidate pairs with sorted packed keys, and routes huge bodies spanning &gt;64 cells through a safe fallback list. On 64 spread bodies, candidate pairs drop from 2,016 down to a tiny fraction.


### 15.3 Collision Layers &amp; Exact Shape Queries

- Layers &amp; Masks: Each PhysicsBody carries a 32-bit layer (default 1) and mask (default 0xFFFFFFFF). Two bodies only interact when (A.layer &amp; B.mask) &amp;&amp; (B.layer &amp; A.mask).
- raycast(): Casts a ray and returns closest RaycastHit (objectId, distance, point, normal). Exact shape tests for Box, Sphere, and Capsule (cylinder shaft + top/bottom hemisphere caps).
- overlapSphere(): Returns entity IDs intersecting a sphere using exact shape-specific distance tests for Sphere, Capsule, and Box.
- PhysicsStats: Total bodies, broadphase candidates, all-pairs baseline, narrowphase tests, collisions detected, and step time (ms) are shown in the Editor Profiler tab.

> **LIMITATION:** No Oriented Bounding Boxes (OBB): Box colliders remain axis-aligned (AABB) and do not rotate with Transform.rotation. Additionally, physics has no angular velocity, rigid-body torque, or hinge/spring joints. Use Sphere or upright Capsule colliders when smooth rounded contact is desired.


## Chapter 16: Audio

Sound turns visual motion into satisfying feedback. AudioEngine supports Windows multimedia playback (winmm), a headless test mode, independent audio channels, built-in synthesized game sounds, and custom .wav files.


### 16.1 Built-In Procedural Sound Clips

Every Horizon Studio project immediately includes six lightweight synthesized tones—no external audio files required to start prototyping:

| Clip Name | Frequency Sweep | Duration | Typical Use |
| --- | --- | --- | --- |
| click | 660 Hz → 880 Hz | 0.06 s | UI button presses &amp; menu ticks |
| jump | 240 Hz → 520 Hz | 0.16 s | Player jump feedback |
| coin | 784 Hz → 1318 Hz | 0.18 s | Collectible pickup chime |
| hit | 190 Hz → 65 Hz | 0.24 s | Hazard collision / damage thud |
| win | 523.25 Hz → 1046.5 Hz | 0.55 s | Level victory fanfare |
| lose | 311.13 Hz → 120 Hz | 0.50 s | Game over cue |


### 16.2 Audio Channels &amp; Loading WAV Files

Audio is mixed under a master volume (default 0.7) across three independent channels: SFX (1.0), Music (0.8), and UI (0.9), each with its own mute flag. To import custom audio, drag-and-drop any uncompressed PCM .wav file onto the Horizon Studio window (it registers using the filename stem), or call audio.loadWavFile() in C++.


### 16.3 Calling Audio from C#

```csharp
Audio.Play("coin", 0.75f);
Audio.Play("win", 0.85f, AudioChannel.UI);
```

> **LIMITATION:** Only PCM .wav files are supported (no MP3, OGG, or FLAC decoders). There is no 3D positional / Doppler attenuation or DSP reverb yet; playback is lightweight 2D stereo/mono triggering via winmm.


## Chapter 17: Input System

Horizon separates low-level hardware polling (Input via GLFW 3.4) from named gameplay actions (InputMap) and safe managed polling for C# scripts (Horizon.Core.Input).


### 17.1 Default InputMap Actions (C++)

| Action Name | Default Key Codes | Keys |
| --- | --- | --- |
| MoveForward | 87, 265 | W, Up Arrow |
| MoveBackward | 83, 264 | S, Down Arrow |
| MoveLeft | 65, 263 | A, Left Arrow |
| MoveRight | 68, 262 | D, Right Arrow |
| Jump | 32 | Space |
| Pause | 80 | P |
| Restart | 82 | R |
| Interact | 69 | E |


### 17.2 C# Script Input Polling

Inside GameBehaviour.Update(float deltaTime), poll keyboard state using Input.GetKey (held), Input.GetKeyDown (pressed this frame), or Input.GetKeyUp (released this frame) with the KeyCode enum (A–Z, Space, Up/Down/Left/Right, Escape, Enter, Tab, F5, LeftShift, LeftControl).

> **LIMITATION:** Note which keys Engine.cpp currently forwards into scriptInput during Play/Standalone mode: W, A, S, D, Up, Down, Left, Right, Space. Gamepad/joystick input and mouse polling inside C# scripts are not exposed yet in ABI v4.


## Chapter 18: Asset Management

Horizon Engine v0.39.2 delivers the complete 3-pane Asset Browser, glTF 2.0 / GLB model importing (with embedded PNG/JPEG extraction), reusable .hmat PBR materials, interactive previews, viewport drag-and-drop, and Asset Registry v2 (HORIZON_ASSET_REGISTRY 2, duplicate GUID/path rejection, backwards compatible with v1).

*[Vector Diagram: asset_pipeline]*


### 18.1 Verified Supported Formats

| Type | Supported Extensions | Notes & Hardening (v0.39.2) |
| --- | --- | --- |
| 3D Models | .obj, .gltf, .glb | ObjLoader + GltfLoader (vendored MIT cgltf.h): positions, normals, UVs, PBR factors, embedded PNG/JPEG/BMP/TGA extraction to assets/imported/, split metallic-roughness G/B channels, deterministic #node:&lt;idx&gt; sub-mesh keys, external dependency tracking. |
| Textures | .png, .jpg/.jpeg, .bmp, .tga, .ppm | stb_image.h (MIT OR Unlicense) for PNG/JPEG plus hardened BMP/TGA/PPM decoders. Pre-decode max dim 8192 px / 128 MB, overflow guards, strict bounds validation. |
| Materials | .hmat (HORIZON_MATERIAL 1) | Reusable PBR material assets with stable GUIDs, surface/emission/UV/4-texture slots, live isolated OpenGL 3.3 FBO preview (Sphere/Cube/Plane), live shared propagation, and synced undo/redo. |
| Audio | .wav (PCM) | Loaded via AudioEngine::loadWavFile() with Preview playback in the Asset Browser. |
| Horizon Files | .hproj, .hscene, .hprefab, .hreg, .dll | Atomic project, scene, prefab, asset registry v2, and compiled C# script assemblies. |

> **LIMITATION:** Not yet supported: .fbx, skeletal glTF animations/rigs, .mp3, and .ogg are not implemented.


### 18.2 Asset Registry v2, Stable GUIDs &amp; Portability

Each discovered file under assets/ is registered in asset_registry.hreg (HORIZON_ASSET_REGISTRY 2, compatible with v1) with an FNV-1a GUID, normalized forward-slash relative path, asset type, file size, last-write timestamp, content hash, import generation, importSettings, external dependencies, and missing flag. Renaming or moving an asset via the Asset Browser or AssetManager::renameOrMoveAsset() preserves its exact GUID. Identical-content files across folders are flagged by findDuplicatesByHash().


### 18.3 Dedicated Asset Browser, Previews &amp; Viewport Drag-and-Drop

- 3-Pane Browser: Left folder tree (with + Create Folder), center Grid / List view (persisted in editor_layout.ini) with search, type filter, sorting, and right-click context menu, plus right Info &amp; Preview pane.
- Real Previews: Cached OpenGL texture thumbnails (Renderer::getPreviewTextureId()), interactive 3D wireframe orbit model preview (drag orbit, wheel zoom, vertex/triangle/dep counts), and WAV playback preview.
- Viewport Drag-and-Drop: Drag models (preserving multi-mesh glTF hierarchies), textures, prefabs, or scenes directly onto the Scene Viewport with full undo/redo and dirty-state tracking.
- Project Portability: Verified by automated relocation testing—copying a complete project folder to a new location and deleting the original reopens all scenes, GUIDs, GLB meshes, and PNG textures with zero missing assets.


---

# Part V — Programming with Horizon

*Understanding the C++20 native architecture, .NET CoreCLR C# scripting, and writing your first script.*

Horizon Engine gives you two complementary ways to build: extend the fast native engine core in C++20, or write safe, hot-reloadable gameplay behaviors in C# powered by .NET 8+ CoreCLR.


## Chapter 19: Understanding the C++ Engine Architecture

Horizon's native core is intentionally clean, modular, and readable. You do not need to navigate millions of lines of macros to trace how a frame reaches your monitor.


### 19.1 Explicit Initialization &amp; Safe Shutdown

In v0.31.0, Engine tracks startup progress with an explicit EngineInitStage enum rather than loose booleans. If any step fails (window creation, OpenGL/GLAD, ImGui, FBO, renderer, audio, or standalone project loading), Engine::shutdown() releases only the subsystems that actually initialized, in strict reverse order—preventing double-destruction or invalid backend calls.

```cpp
// Simplified from src/main.cpp
int main(int argc, char** argv)
{
    horizon::EngineLaunchOptions options;
    // Parses --game <project.hproj>, --scene <file.hscene>, --version
    horizon::Engine engine;
    if (!engine.initialize(1280, 720, horizon::getEngineTitle(), options))
        return 1;
    engine.run();
    return 0;
}
```


### 19.2 World Ownership &amp; Entity Lifetime

World owns every GameObject via std::unique_ptr&lt;GameObject&gt;. Never store raw GameObject* or GameObject&amp; references across undo/redo, scene loads, or Play Mode transitions—always store the stable std::uint64_t entity ID and look it up via world.findObjectById(id). When an entity is deleted with world.removeObject(id), its ID enters destroyedIds so future entities never alias it.

```cpp
// Safe ID-based lookup pattern across undo/redo or frames
const std::uint64_t heroId = world.createObject("Hero").getId();
// Later (even after undo/redo or deletions):
if (world.isEntityAlive(heroId))
{
    if (horizon::GameObject* hero = world.findObjectById(heroId))
        hero->getTransform().position.y += 1.0f;
}
```


### 19.3 Communication Between Systems

- Engine → Editor: Passes an EditorContext struct bundling references to World, AssetManager, Renderer, PhysicsWorld, AudioEngine, ScriptEngine, Profiler, ProjectConfig, and PlayableGame.
- Engine → Renderer: Reads World transforms, meshes, materials, and lights, draws shadow map + PBR + skybox + transparency + gizmos into either the offscreen viewport Framebuffer or window backbuffer.
- Engine → Scripting: Binds an explicit ScriptCallbackContext containing World*, AudioEngine*, and ScriptInputSnapshot* before invoking managed lifecycle methods.


## Chapter 20: C# Scripting

C# is Horizon Engine's primary gameplay scripting language. Rather than embedding a toy interpreter or fake code runner, Horizon dynamically hosts the real .NET 8+ CoreCLR runtime through hostfxr.

*[Vector Diagram: scripting_abi]*


### 20.1 CoreCLR Hosting &amp; C-ABI v4

- Horizon.Core.dll: Pure safe C# public SDK (Vec3, KeyCode, AudioChannel, HitResult, SerializeFieldAttribute, Entity, GameBehaviour, Transform, Material, PhysicsBody, Input, Time, Debug, Audio, Physics, Scene). No unsafe code required in user scripts.
- Horizon.Runtime.dll: Managed host that bridges native C-ABI v4 function pointers (kScriptingAbiVersion = 2, compile-time layout checked via static_assert in ScriptInterop.hpp) and pins EngineBridge safely against garbage collection.
- No file locking: User script DLLs are loaded via MemoryStream inside a collectible AssemblyLoadContext (isCollectible: true), allowing recompilation while Horizon Studio runs.
- Validate-Before-Unload Hot-Reload (v0.31.0): Reloading loads and validates the candidate assembly before unloading the previous ALC. If a reload fails, your previously working scripts stay intact.
- Exception Isolation: Every managed lifecycle call is wrapped in try/catch. Errors are counted, logged to the Console panel with stack traces, and never crash C++ or block sibling scripts.


### 20.2 Script Lifecycle Callbacks

| Method | When Called | Typical Use |
| --- | --- | --- |
| Awake() | Immediately after scripts instantiate | Cache starting positions (e.g., HazardPatrol.origin) |
| Start() | After Awake() completes on all scripts | Safe place for Scene.FindByName &amp; GetComponent&lt;T&gt;() |
| Update(float dt) | Every frame while active | Input polling, movement, rotation, timers |
| FixedUpdate(float fdt) | Fixed physics timestep (1/60 s) | Deterministic physics/velocity adjustments |
| OnCollisionEnter(Entity) | Solid collision contact | Impact sounds, bouncing, damage |
| OnTriggerEnter(Entity) | Trigger volume overlap | Coins, checkpoints, hazard zones |
| OnDestroy() | At most once on destroy/unload | Cleanup (guarded against duplicate firing in v0.31.0) |


### 20.3 Compiler Discovery Priority (v0.31.0)

ScriptCompiler::findCSharpCompiler() searches in strict order: (1) explicit user path via setConfiguredCompilerPath(), (2) HORIZON_CSC / CSC environment variables, (3) Visual Studio Build Tools / Community / Pro / Enterprise Roslyn csc.exe, and (4) installed .NET SDK Roslyn csc.dll.

> **LIMITATION:** Horizon Studio does not include a built-in breakpoint debugger. Pass /debug:portable PDBs (enabled by ScriptCompiler) and attach an external debugger such as Visual Studio, VS Code, or Rider. Also note: CoreCLR itself can only initialize once per OS process, while user script assemblies reload freely.


## Chapter 21: Creating Your First Script

Let's create, compile, attach, and run a real C# GameBehaviour script that spins an object smoothly and exposes an editable speed property in the Inspector.


### 21.1 Step 1 — Generate a Script Template

Open the bottom drawer in Horizon Studio, switch to the C# Scripting tab, type SpinObject into New Script, pick Rotator from the template dropdown (templates: Behaviour, PlayerController, TriggerZone, Rotator), and click Create .cs. Horizon creates scripts/SpinObject.cs.

```csharp
using Horizon.Core;

namespace GameScripts
{
    public class SpinObject : GameBehaviour
    {
        [SerializeField] public float SpinSpeed = 90.0f;

        public override void Update(float deltaTime)
        {
            Transform.Rotate(new Vec3(0f, SpinSpeed * deltaTime, 0f));
        }
    }
}
```


### 21.2 Step 2 — Compile the Script Assembly

You can compile scripts into a .dll referencing managed/Horizon.Core.dll using Roslyn csc.exe (or generate a .csproj via Build → Generate C# .csproj to edit in VS Code / Visual Studio / Rider):

```powershell
csc.exe /target:library /nologo /nostdlib+ /noconfig /optimize+ /debug:portable `
  /out:scripts\MyGame.Scripts.dll `
  /reference:"C:\Program Files\dotnet\shared\Microsoft.NETCore.App\8.0.29\System.Private.CoreLib.dll" `
  /reference:"C:\Program Files\dotnet\shared\Microsoft.NETCore.App\8.0.29\System.Runtime.dll" `
  /reference:"C:\Program Files\dotnet\shared\Microsoft.NETCore.App\8.0.29\netstandard.dll" `
  /reference:managed\Horizon.Core.dll `
  scripts\SpinObject.cs
```


### 21.3 Step 3 — Load, Attach &amp; Test

1. In the C# Scripting tab, enter scripts/MyGame.Scripts.dll in Script DLL and click Load.
2. Select a cube or pyramid in the Hierarchy.
3. In the Inspector → C# Scripts section, attach GameScripts.SpinObject.
4. Edit the reflected SpinSpeed field right in the Inspector (for example, 140).
5. Press F5 (Play Mode). The object spins immediately at 140°/s!
6. Modify the .cs file, recompile the DLL, and click Hot-Reload—your serialized SpinSpeed value is preserved.

> **ERROR:** "Required C# script assembly missing" during export or load: Confirm the path in your .hproj (SCRIPT_ASSEMBLY) matches your compiled .dll path relative to the project root, and check the C# Scripting tab diagnostics for Roslyn syntax errors.


---

# Part VI — Build Your First Game

*Build, debug, and export a complete playable 3D collectible game using verified Horizon Engine v0.39.2 features.*

Theory clicks when you build something real. In this part, you will build Horizon Starter: The Collectible Adventure—based directly on the verified APIs powering examples/SkyCollectorCS/—then test, debug, and export it as a standalone Windows game.


## Chapter 22: Project Tutorial: Horizon Starter — The Collectible Adventure

In Horizon Starter: The Collectible Adventure, the player navigates a sunlit floating arena, dodges a patrolling red hazard, collects glowing golden pyramids (coins), and reaches a goal beacon once all coins are collected—earning chimes, victory fanfare, and Console score updates.

*[Vector Diagram: dev_workflow]*

> **LIMITATION:** Honest HUD Note: Horizon v0.39.2 does not include a built-in in-game 2D Canvas UI overlay editor for score text. Score, lives, remaining coins, and win/lose messages are tracked on GameManager (visible live in the Inspector via [SerializeField]), logged to the Console via Debug.Log, and signaled audibly via Audio.Play("coin" / "hit" / "win" / "lose").


### Stage 1–2 — Create Project &amp; Main Scene

1. Launch Horizon Studio → File → New Project...
2. Set Name to CollectibleAdventure, Location to Documents\Horizon Projects, Template to Empty 3D (PBR), and click Create Project.
3. Open File → Save Scene (Ctrl+S) to confirm scenes/main.hscene saves cleanly.


### Stage 3–5 — Build Environment, Player &amp; Lighting

1. Select Ground in the Hierarchy. Set Position (0, -0.5, 0), Scale (18, 1, 18), Material albedoMap = grid, roughness = 0.72, Physics Enabled, Type Static.
2. Select SunLight. Ensure Light Type is Directional, Intensity 1.25, Direction (-0.45, -1, -0.35).
3. Rename BrassCube (or create a Cube) to Player, Tag player, Position (0, 1.4, 5.5), Scale (0.9, 0.9, 0.9), Color (0.18, 0.72, 1.0), Metallic 0.3, Roughness 0.35, Physics Enabled, Type Dynamic, Restitution 0.05, Friction 0.7.
4. Select Create → Empty Object, rename it to GameManager (Mesh = None).


### Stage 6–7 — Add Collectibles, Hazard &amp; Trigger Physics

1. Create a Pyramid, name it Coin_1, Tag coin, Position (0, 0.9, 1.5), Scale (0.65, 0.65, 0.65), Color (1.0, 0.82, 0.14), Metallic 0.9, Roughness 0.22. Enable Physics: Type Static, check isTrigger.
2. Duplicate (Ctrl+D) Coin_1 into Coin_2 at (-3.2, 0.9, 2.5) and Coin_3 at (3.2, 0.9, 2.5).
3. Create a Cube, name it Hazard_1, Tag hazard, Position (0, 0.55, -1.0), Scale (1.1, 1.1, 1.1), Color (0.95, 0.22, 0.22). Enable Physics: Type Kinematic, check isTrigger.
4. Create a Cylinder, name it Goal, Tag goal, Position (0, 0.5, -5.5), Scale (1.2, 1.0, 1.2), Color (0.77, 0.61, 0.31), Emissive Intensity 0.4. Enable Physics: Type Static, check isTrigger.


### Stage 8–12 — Create C# Gameplay Scripts

Create the following C# scripts under scripts/ (these match the verified Horizon.Core API used in examples/SkyCollectorCS/, extended with a Goal check):

```csharp
using Horizon.Core;

namespace CollectibleAdventure
{
    public class GameManager : GameBehaviour
    {
        [SerializeField] public int Score = 0;
        [SerializeField] public int CoinsRemaining = 0;
        [SerializeField] public int Lives = 3;
        [SerializeField] public bool HasWon = false;
        [SerializeField] public bool IsGameOver = false;

        public override void Start()
        {
            Score = 0;
            Lives = 3;
            HasWon = false;
            IsGameOver = false;
            CoinsRemaining = Scene.FindAllByTag("coin").Length;
            Debug.Log($"Adventure started! Coins remaining: {CoinsRemaining}");
        }

        public void AddCoinScore(int points)
        {
            if (HasWon || IsGameOver) return;
            Score += points;
            if (CoinsRemaining > 0) CoinsRemaining--;
            Audio.Play("coin", 0.75f);
            Debug.Log($"Coin! Score: {Score} | Left: {CoinsRemaining}");
        }

        public void TryFinishAtGoal()
        {
            if (HasWon || IsGameOver) return;
            if (CoinsRemaining <= 0)
            {
                HasWon = true;
                Audio.Play("win", 0.85f);
                Debug.Log("VICTORY! You collected all coins and reached the goal!");
            }
            else
            {
                Debug.LogWarning($"Collect {CoinsRemaining} more coin(s) before the Goal!");
            }
        }

        public void DamagePlayer()
        {
            if (HasWon || IsGameOver) return;
            Lives--;
            Audio.Play("hit", 0.8f);
            if (Lives <= 0)
            {
                IsGameOver = true;
                Audio.Play("lose", 0.85f);
                Debug.LogWarning("GAME OVER!");
            }
        }
    }
}
```

```csharp
using Horizon.Core;

namespace CollectibleAdventure
{
    public class PlayerController : GameBehaviour
    {
        [SerializeField] public float MoveSpeed = 7.0f;
        [SerializeField] public float JumpForce = 8.4f;
        [SerializeField] public Vec3 SpawnPoint = new Vec3(0f, 1.4f, 5.5f);
        private GameManager gm;
        private float hitCooldown;

        public override void Start()
        {
            var e = Scene.FindByName("GameManager");
            if (e.IsValid) gm = e.GetComponent<GameManager>();
        }

        public override void Update(float deltaTime)
        {
            if (hitCooldown > 0f) hitCooldown -= deltaTime;
            Vec3 dir = Vec3.Zero;
            if (Input.GetKey(KeyCode.W) || Input.GetKey(KeyCode.Up)) dir.Z -= 1f;
            if (Input.GetKey(KeyCode.S) || Input.GetKey(KeyCode.Down)) dir.Z += 1f;
            if (Input.GetKey(KeyCode.A) || Input.GetKey(KeyCode.Left)) dir.X -= 1f;
            if (Input.GetKey(KeyCode.D) || Input.GetKey(KeyCode.Right)) dir.X += 1f;

            Vec3 vel = Entity.Physics.Velocity;
            if (dir.LengthSquared > 0f) { dir = dir.Normalized; vel.X = dir.X * MoveSpeed; vel.Z = dir.Z * MoveSpeed; }
            else { vel.X *= 0.85f; vel.Z *= 0.85f; }

            if (Input.GetKeyDown(KeyCode.Space) && Entity.Physics.IsGrounded)
            {
                vel.Y = JumpForce;
                Audio.Play("jump", 0.65f);
            }
            Entity.Physics.Velocity = vel;
            if (Transform.Position.Y < -6.0f) Respawn();
        }

        public override void OnTriggerEnter(Entity other)
        {
            if (other.Tag == "hazard" && hitCooldown <= 0f) Respawn();
            else if (other.Tag == "goal") gm?.TryFinishAtGoal();
        }

        private void Respawn()
        {
            hitCooldown = 1.0f;
            Transform.Position = SpawnPoint;
            Entity.Physics.Velocity = Vec3.Zero;
            gm?.DamagePlayer();
        }
    }
}
```

Also add CoinSpinner.cs (spins coins and calls gm?.AddCoinScore(ScoreValue) inside OnTriggerEnter when other.Tag == "player", hiding itself via Entity self = Entity; self.IsVisible = false;) and HazardPatrol.cs (oscillates using MathF.Sin(Time.ElapsedTime * Speed + PhaseOffset) * Amplitude). Both files match examples/SkyCollectorCS/ verbatim.


### Stage 13–15 — Test, Save &amp; Export

1. Compile all four .cs files into scripts/CollectibleAdventure.Scripts.dll referencing managed/Horizon.Core.dll.
2. Load the DLL in the C# Scripting tab, attach each script to its matching entity, and save your scene (Ctrl+S).
3. Press F5 to play! Move with WASD / Arrows, jump with Space, collect all three coins, dodge the red hazard, and touch the brass Goal cylinder.
4. Press F5 again to return safely to Editor Mode (your scene restores automatically).
5. Open Build &amp; Export, choose Release, enter an export path, and click Export Standalone Game.

> **EXPECTED:** Upon touching all 3 coins and entering the Goal trigger, the win fanfare plays, VICTORY! You collected all coins and reached the goal! logs to the Console, and GameManager.HasWon becomes true.


## Chapter 23: Testing and Debugging

Catching bugs early keeps game development fun. Horizon provides built-in Console logging, FPS/physics profiling, exception isolation, and missing-asset diagnostics.


### 23.1 Using the Console &amp; Profiler Tabs

- Console Tab: Color-coded timestamps (Warm Silver = Info, Antique Brass = Warning, Red = Error). Toggle Auto-scroll or click Clear before each Play Mode test.
- Profiler Tab: Displays live FPS, Frame ms (Avg / Min / Max), object counts, draw calls, triangles, active lights, droppedPointLights, and PhysicsStats (total bodies, broadphase candidate pairs vs. all-pairs baseline, narrowphase tests, collisions, step ms).
- C# Exception Counter: Check Exceptions in the C# Scripting tab. Managed exceptions are caught safely, never crash the engine, and include class/method/stack info.


### 23.2 Common Issues Checklist

| Symptom | Likely Cause | Fix |
| --- | --- | --- |
| Coin does not trigger | isTrigger unchecked or mismatched layer/mask | Enable isTrigger on coin &amp; confirm Player Tag is player. |
| Player falls through floor | Floor Physics disabled or Player missing collider | Set Floor to Static and Player to Dynamic. |
| Script edits not visible | Forgot to recompile DLL or click Hot-Reload | Recompile *.Scripts.dll, then click Hot-Reload. |
| Texture looks missing/stale | Path outside project root or replaced externally | Move asset into assets/ and click Reimport Changed. |


## Chapter 24: Exporting and Distributing Games

In v0.31.0, BuildPipeline performs a strict, profile-aware, atomic staged export so broken or half-copied builds are never reported as successful.

*[Vector Diagram: export_pipeline]*


### 24.1 Build Profiles &amp; Strict Validation

- Development profile: Selects build/development/Horizon.exe (Debug build with symbols).
- Release profile: Selects build/release/Horizon.exe (optimized Release build).
- Hard validation errors: Missing engine executable, missing startup scene, missing configured SCRIPT_ASSEMBLY DLL, or missing required managed runtime files when scripts are configured. On any error, the temporary .staging-* folder is deleted and the target output folder is untouched.
- Portable paths &amp; spaces: Export output paths containing spaces and nested assets/ subdirectories are fully supported. Generated RunGame.bat quotes paths safely and uses cd /d "%~dp0".


### 24.2 Exported Game Folder &amp; Manifest

A successful export contains &lt;GameName&gt;.exe, &lt;GameName&gt;.hproj, asset_registry.hreg (if present), your startup scene, managed/, your script assembly, nested assets/, RunGame.bat, and a detailed export_manifest.txt recording EngineVersion, ProjectVersion, Profile, SourceExecutable, BuildTimestamp (UTC), RuntimeRequirements, IncludedAssetCount, Files, and Status: SUCCESS.


### 24.3 Sharing Your Game

Zip the entire exported folder and share it. Recipients on Windows 10/11 x64 need an OpenGL 3.3 GPU and (for C# scripted games) the .NET 8+ x64 Runtime. They do not need Horizon Studio, CMake, MSVC, or the .NET SDK.


### 24.4 Packaging the Engine Distribution (Maintainers)

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package_game.ps1 -BuildDir build/release -OutputDir dist/HorizonEngine-v0.32.0
powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1 -OverwriteExisting
```


---

# Part VII — Advanced Information

*File formats, CLI usage, performance tuning on integrated GPUs, troubleshooting, and honest roadmap.*

This part serves as the technical deep dive for power users, educators, and engine contributors: exact plain-text file format specifications, every verified CLI switch, practical optimization tips, diagnostic tables, and an honest summary of current limitations and future directions.


## Chapter 25: Project Structure and File Formats

All Horizon Engine metadata formats are clean, human-readable text files designed for easy inspection, debugging, and Git version control.


### 25.1 Project File (.hproj — HORIZON_PROJECT 1)

```hproj
HORIZON_PROJECT 1
NAME "SkyCollectorCS"
VERSION "0.39.2"
ENGINE_VERSION "0.39.2"
ASSET_REGISTRY "asset_registry.hreg"
STARTUP_SCENE "sky_collector_cs.hscene"
ASSETS_DIR "assets"
SCENES_DIR "."
SCRIPTS_DIR "."
SCRIPT_ASSEMBLY "scripts/SkyCollectorCS.Scripts.dll"
WINDOW 1280 720
QUALITY medium
END_PROJECT
```


### 25.2 Scene File (.hscene — HORIZON_SCENE 2)

Fully backwards compatible with HORIZON_SCENE 1. Saves atomically via temporary file + rename. Supports AMBIENT, OBJECT, TAG, POSITION, ROTATION, SCALE, COLOR, MATERIAL, PBR extensions, MESH, LIGHT, PHYSICS, AUDIO, SCRIPT, and SCRIPT_FIELD:

```hscene
HORIZON_SCENE 2
AMBIENT 0.45 0.58 0.8 0.35
OBJECT 5 "Coin_1"
TAG "coin"
POSITION 0 0.9 1.5
MESH pyramid
PHYSICS static 1 1 0.2 0.5 0 0 0 0.5 0.5 0.5 1 1
SCRIPT "SkyCollectorCS.CoinSpinner" 1 2
SCRIPT_FIELD "SpinSpeed" float 125
SCRIPT_FIELD "ScoreValue" int 100
END_OBJECT
```


### 25.3 Other Horizon Files

| File / Extension | Format | Purpose |
| --- | --- | --- |
| asset_registry.hreg | HORIZON_ASSET_REGISTRY 2 | Maps stable FNV-1a GUIDs to normalized relative paths, types, hashes, write ticks, dependencies, import settings, and missing flags (rejects duplicate GUIDs/paths; v1 compatible). |
| *.hmat | HORIZON_MATERIAL 1 | Reusable PBR material asset storing surface values, emission, 4 relative texture slots, UV scale/offset, filter/wrap modes, and stable GUID (atomic save + synced undo/redo). |
| *.hprefab | Text prefab record | Reusable entity blueprint preserving transform, PBR material, textures, light, physics, audio, and scripts. |
| editor_layout.ini | HORIZON_LAYOUT 1 | Atomically persists sidebar widths, bottom drawer height/tab (including Materials), visibility flags, Asset Browser view/sort, and snap settings. |
| preferences.ini | HORIZON_PREFS 1 | Stored in %LOCALAPPDATA%\HorizonEngine\: Welcome Screen preference, default project storage dir, recent projects, quality preset, custom overrides, and profiler history length. |
| export_manifest.txt | Key–value report | Records actual export version, profile, source exe, UTC timestamp, requirements, asset count, and status. |
| Horizon.runtimeconfig.json | JSON | Configures CoreCLR to target net8.0 with rollForward: LatestMajor. |


## Chapter 26: Command-Line Usage

Below are all command-line arguments verified directly inside src/main.cpp. Arguments not listed here are not implemented.

| Flag | Arguments | Behavior |
| --- | --- | --- |
| (none) | — | Launches Horizon Studio editor at 1280×720. |
| --game | &lt;path.hproj&gt; | Launches directly into Standalone Game Mode (no editor chrome), loads project &amp; startup scene, exits with code 1 on failure. |
| --project | &lt;path.hproj&gt; | Opens a project directly inside Horizon Studio Editor (transactional load; reports error without demo fallback if startup scene fails). |
| --scene | &lt;path.hscene&gt; | Opens a specific scene directly in Horizon Studio (reports error popup if load fails). |
| --run-benchmarks | &lt;outDir&gt; | Runs all 5 reproducible GPU benchmark scenarios (Empty, Locomotive55Mesh, LargeObjectCount, TextureHeavy, MaterialHeavy), restores original world, and exports CSV/JSON. |
| --version | — | Prints Horizon Engine 0.39.2 and exits immediately with code 0. |

```powershell
Horizon.exe
Horizon.exe --version
Horizon.exe --project "examples\SkyCollectorCS\SkyCollectorCS.hproj"
Horizon.exe --game "examples\SkyCollectorCS\SkyCollectorCS.hproj"
Horizon.exe --scene "examples\FirstPlayable\sky_collector.hscene"
Horizon.exe --run-benchmarks "out\benchmarks\v0.39.2"
```

> **NOTE:** Horizon.exe accepts --project for Editor Mode, --game for Standalone Play Mode, --scene for direct scene load, and --run-benchmarks &lt;outDir&gt; for automated hardware benchmarking. It does not accept a bare positional .hproj filename.


## Chapter 27: Performance Optimization

Horizon Engine is built for modest PCs and integrated graphics. Rather than quoting synthetic benchmarks, here are practical, source-backed optimization techniques you can measure directly in the Profiler tab.

- Start on the right quality preset: Switch integrated Intel laptops to Low (skips shadow pass, PBR, skybox, Soft Glow) or Medium (1024×1024 shadows, 4 point lights). Reserve High (2048×2048 shadows, 8 point lights, Soft Glow) for capable GPUs.
- Watch droppedPointLights: Keep active point lights within your preset budget (4 on Medium, 8 on High) so lighting stays predictable and fast.
- Tune physics broadphase cell size: The default spatial-hash cell size is 4.0 units. If your game world uses very large or tiny objects, tune PhysicsWorld::setBroadphaseCellSize() to roughly 2× the average body size.
- Use Static bodies for scenery: Floors, walls, and platforms that never move should always be Static (and use isTrigger only where overlaps are needed).
- Optimize textures &amp; meshes: Keep textures reasonably sized (e.g., 256–1024 px rather than 4096–8192 px) and keep .obj meshes compact—uncompressed BMP/TGA textures consume memory proportionally to width × height × 4 bytes.
- Profile with VSync awareness: With VSync ON (default), FPS caps at your monitor refresh rate (e.g., 60 Hz). Check Frame ms rather than FPS alone to measure real workload headroom.
- Avoid heavy allocations in Update(): Cache entity references (like GameManager) in Start() rather than calling Scene.FindByName() every frame.


## Chapter 28: Troubleshooting

Quick symptom → cause → verified solution guide for common installation, editor, asset, scripting, and export issues.

| Symptom | Possible Cause | Verified Solution |
| --- | --- | --- |
| Setup says compatible .NET Runtime not found | Missing x64 Microsoft.NETCore.App ≥ 8 or hostfxr.dll | Install x64 .NET 8.0 Runtime (or newer major) from Microsoft; verify via dotnet --list-runtimes. |
| Setup blocks directory selection | Target folder is non-empty and does not contain Horizon.exe | Choose an empty folder or your existing Horizon Engine install directory. |
| Editor won't start / GL error | GPU driver lacks OpenGL 3.3 Core | Update GPU drivers; test on discrete GPU if available. |
| Shortcuts don't work | Keyboard focus is inside an ImGui text box | Click outside the text input field (WantCaptureKeyboard protection is intentional). |
| C# script won't compile | No Roslyn csc.exe or .NET SDK found | Install VS Build Tools (Roslyn) or .NET 8+ SDK, or set HORIZON_CSC env var. |
| Hot-reload failed silently? | Check Console / Scripting diagnostics | v0.31 preserves your previous working assembly on failed reload—fix compile error and reload. |
| Export fails with missing script DLL | Configured SCRIPT_ASSEMBLY not yet compiled | Compile the project's .Scripts.dll before exporting; v0.31 treats missing required scripts as a hard error. |
| Asset shows in missing list | File deleted/moved or path outside project root | Restore the file inside assets/ and click Reimport Changed. |


## Chapter 29: Known Limitations and Roadmap

Transparency builds trust. Below is the honest status of what Horizon Engine v0.39.2 does not include today, alongside planned future milestones (see docs/ROADMAP.md; no promised release dates).


### 29.1 Current Known Limitations (v0.39.2)

| Area | Current Limitation |
| --- | --- |
| Rendering | Soft Glow is a single-pass bright-threshold lift, not multi-pass HDR separable Gaussian blur bloom. Max 8 active point lights. |
| Physics | Built-in collider backend uses axis-aligned AABBs. Optional Jolt Physics v5.7.0 backend adds rigid bodies, mesh shapes, raycasts, and wheeled vehicle dynamics. |
| Editor UI | Dear ImGui v1.91.9b master branch (no floating docking branch); uses resizable split panes saved in editor_layout.ini. |
| In-Game UI | No built-in visual 2D Canvas/HUD widget editor for player score overlays. |
| C# Scripting | No built-in breakpoint debugger (use /debug:portable PDBs externally). CoreCLR ABI v4 exposes transforms, input, physics, and vehicle telemetry APIs. |
| Asset Formats | No .fbx, skeletal glTF animations/rigs, .mp3, or .ogg decoders. Supported: .obj, .gltf, .glb, .png, .jpg/.jpeg, .bmp, .tga, .ppm, .hmat, PCM .wav. |
| Audio | Public releases ship with the built-in software mixer (winmm). An optional compile-time FMOD Studio adapter (HORIZON_ENABLE_FMOD=OFF) is provided without bundled proprietary SDK files. |
| Packaging | Unsigned local installer (no Authenticode certificate yet). Proprietary commercial games such as Horizon Drive are distributed separately and excluded from the public engine installer. |
| Verification | CTest suites verified in Release &amp; Debug (MSVC /W4); real GPU profiling verified on Intel Arc 130T (v0.34.1–v0.39.2). |


### 29.2 Future Roadmap

- Completed: v0.32.0 (Viewport Interaction), v0.33.0 (Editor Refinement), v0.34.0–v0.34.2 (Asset Pipeline, Welcome Screen, Embedded GLB Textures), v0.35.0 (Material Editor &amp; .hmat), v0.36.0 (Async GPU Profiler &amp; Benchmarks), v0.37.0–v0.37.1 (Stability, Synced Undo/Redo &amp; Transactional Project Open), v0.38.0 (GPU Instancing, Frustum Culling &amp; LOD), v0.39.0–v0.39.2 (Vehicle Physics, Jolt v5.7.0 Backend, Hybrid Audio Architecture &amp; C-ABI v4).
- Planned: Extended editor tooling, visual UI layout tools, richer C# diagnostics/IDE integration, build presets, automated pre-export validation, and Linux/macOS packaging exploration.


---

# Part VIII — Reference

*Glossary, verified keyboard shortcuts, C++/C# API summary, FAQ, contributing, and credits.*

Keep this final part close as your everyday desk reference while building projects in Horizon Studio, scripting in C#, or contributing to the C++20 engine repository.


## Chapter 30: Glossary

| Term | Definition |
| --- | --- |
| AABB | Axis-Aligned Bounding Box—a collision box aligned strictly with world X/Y/Z axes (does not rotate). |
| ABI (C-ABI v4) | Application Binary Interface defining the exact binary contract (HorizonNativeApi) between C++20 and C#. |
| ACES Tone Mapping | Filmic curve compressing bright HDR shading values gracefully into displayable sRGB range. |
| ALC (Collectible) | AssemblyLoadContext with isCollectible: true allowing C# script DLLs to unload and hot-reload. |
| Asset Registry | asset_registry.hreg manifest mapping stable FNV-1a GUIDs to project-relative asset paths and hashes. |
| Broadphase | Fast first physics pass (spatial-hash grid) eliminating far-apart pairs before exact narrowphase checks. |
| CoreCLR / hostfxr | The official .NET runtime engine loaded dynamically at runtime via Microsoft's hostfxr.dll. |
| FBO (Framebuffer) | Offscreen OpenGL render target used for the Horizon Studio viewport and directional shadow maps. |
| GUID | Globally Unique Identifier (stable FNV-1a hash) keeping asset references distinct even with duplicate filenames. |
| MTV | Minimum Translation Vector—smallest push needed to separate two overlapping physics colliders. |
| PBR | Physically Based Rendering (Cook-Torrance GGX) modeling light interaction via albedo, metallic, and roughness. |
| PCF (3×3) | Percentage-Closer Filtering—averages neighboring shadow depth samples to soften shadow edges. |
| Prefab (.hprefab) | Saved reusable template of a configured entity (components, materials, physics, scripts). |
| Tombstone ID | Retired entity ID stored in World::destroyedIds so deleted IDs are never reused. |
| Trigger Volume | Collider with isTrigger = true that emits OnTriggerEnter without physical repulsion. |


## Chapter 31: Keyboard Shortcuts and Controls

Every shortcut below is verified directly against src/Core/Engine.cpp, src/Editor/Editor.cpp, and src/Editor/ViewportInteraction.cpp.


### 31.1 Editor &amp; Viewport Shortcuts (Respect ImGui Text Focus)

| Shortcut | Action |
| --- | --- |
| RMB + drag | Orbit viewport camera around pivot |
| MMB + drag | Pan viewport camera along view plane |
| Mouse wheel | Zoom viewport camera (or Ortho size) |
| F | Focus camera on selected object (scene fallback) |
| Home | Reset camera to default scene view |
| Left-click object | Select object via exact ray picking (empty space deselects) |
| Ctrl + left-click | Toggle object in multi-selection |
| Escape | Cancel active gizmo transform (or exit Horizon Studio if idle) |
| Shift + Scale Drag | Uniform scaling along all axes (or use brass center cube) |
| Ctrl+S | Save active scene |
| Ctrl+Z / Ctrl+Y | Undo / Redo last edit or drag transaction |
| Ctrl+D / Delete | Duplicate / Delete selected object(s) |
| Tab *(optional)* | Toggle legacy free-fly capture (WASD/EQ + mouse) |
| F5 | Start / Stop Play Mode |


### 31.2 Play Mode Controls

| Control | Action |
| --- | --- |
| W / A / S / D or Arrow Keys | Move player |
| Space | Jump (when grounded) |
| P | Pause / Resume session |
| R | Restart session |
| F5 | Stop Play Mode and restore pre-play editor world |


## Chapter 32: API and Technical Reference


### 32.1 C# Public SDK (Horizon.Core.dll)

| Type / Class | Key Verified Members |
| --- | --- |
| Vec3 | X, Y, Z, Zero, One, Up, Forward, Right, Length, LengthSquared, Normalized, Dot, Cross, Lerp, + - * / |
| Entity | Id, IsValid, Name, Tag, IsVisible, Transform, Material, Physics, GetComponent&lt;T&gt;(), GetComponents&lt;T&gt;(), Destroy() |
| Transform | Position, Rotation, Scale, Translate(Vec3), Rotate(Vec3) |
| Material | Color, Metallic, Roughness |
| PhysicsBody | Velocity, IsGrounded |
| GameBehaviour | Entity, Transform, Name, Tag, Awake, Start, Update, FixedUpdate, OnCollisionEnter, OnTriggerEnter, OnDestroy |
| Input | GetKey(KeyCode), GetKeyDown(KeyCode), GetKeyUp(KeyCode) |
| Time | DeltaTime, FixedDeltaTime, ElapsedTime, FrameCount |
| Debug | Log(obj), LogWarning(obj), LogError(obj) |
| Audio | Play(clip, vol), Play(clip, vol, AudioChannel) (SFX, Music, UI) |
| Physics | Raycast(origin, dir, out HitResult, maxDist, ignoreId, mask) |
| Scene | EntityCount, FindByName, FindByTag, FindAllByTag, CreateObject, DestroyObject |


### 32.2 Key C++20 Engine Classes (include/horizon/)

| Header / Class | Core Responsibilities |
| --- | --- |
| Engine | initialize(w, h, title, options), run(), shutdown() (explicit EngineInitStage) |
| World | createObject, removeObject, isEntityAlive, wasEntityDestroyed, findObjectById, duplicateObject, cloneInto, getWorldModelMatrix |
| EditorHistory | pushSnapshot, beginTransaction, commitTransaction, cancelTransaction, undo, redo |
| ViewportInteraction | invertMat4, screenToRay, pickSceneEntity, hitTestMove/Rotate/ScaleGizmo, snapValue, ViewportInteractionMode |
| AssetRegistry &amp; PathResolver | resolveInProject, isInsideDirectory, scanDirectory, save, load, findByGuid, findByRelativePath |
| AssetManager | importProjectAssets, reimportAsset, reimportAllChanged, loadObjMesh, loadTexture, removeTexture, getTextureCacheVersion |
| PhysicsWorld | fixedUpdate, step, raycast, overlapSphere, setBroadphaseCellSize, getLastStats |
| AudioEngine | initialize, loadWavFile, registerTone, playClip, setChannelVolume, setChannelMuted |
| ScriptEngine &amp; ScriptCompiler | initialize, loadAssembly, reloadAssembly, compileScripts, findCSharpCompiler, generateCsProj |
| ProjectManager &amp; BuildPipeline | createProject, load, save, resolveBinaryDirForProfile, validateProject, exportStandaloneGame |


## Chapter 33: Frequently Asked Questions


#### Is Horizon Engine really free?

Yes. It is released under the permissive MIT License (LICENSE). You can use, study, modify, and ship commercial or personal games without fees or royalties.


#### Do I need Visual Studio or the .NET SDK to run Horizon Studio?

No. Running Horizon Studio or playing exported games only requires the .NET 8.0 (x64) Runtime (or newer major version like .NET 9/10). You only need Roslyn csc.exe (VS Build Tools) or the .NET SDK if you compile new C# scripts or build the engine from C++ source.


#### Will Horizon run on an integrated Intel GPU?

Yes. OpenGL 3.3 Core is specifically targeted for integrated hardware. Use the Low preset for fastest performance or Medium for PBR + 1K shadows.


#### Which asset formats are supported?

Supported formats in v0.39.2 are .obj, .gltf, and .glb models; .png, .jpg/.jpeg, .bmp, .tga, and .ppm textures; .hmat reusable PBR materials; and PCM .wav audio. .fbx, skeletal glTF animation, .mp3, and .ogg are not yet implemented.


#### Can I open old v0.30 projects?

Yes. HORIZON_PROJECT 1 and HORIZON_SCENE 1/2 files stay compatible. Opening a v0.30 project automatically scans assets/, creates asset_registry.hreg, and migrates in-project absolute paths to relative paths.


#### Where are my projects stored when I uninstall?

Keep projects outside C:\Program Files\Horizon Engine (for example, Documents\Horizon Projects). The uninstaller never deletes user projects.


## Chapter 34: Contributing to Horizon Engine

Contributions, bug reports, tests, and documentation improvements are welcome inside the development workflow.


### 34.1 Building from Source (Windows x64 + MSVC)

```powershell
# Release build
cmake -S . -B build/release -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure

# Development (Debug) build
cmake -S . -B build/development -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/development
ctest --test-dir build/development --output-on-failure
```


### 34.2 Engineering &amp; PR Standards

- Maintain clean C++20 compiling with zero warnings under MSVC /W4.
- Preserve OpenGL 3.3 Core compatibility and integrated-GPU performance.
- Preserve C-ABI v4 compatibility and HORIZON_SCENE 1/2 backwards compatibility.
- Add headless CTest regression coverage for bug fixes and new systems (note: ScriptingTest automatically skips cleanly when Roslyn/.NET prerequisites are absent).
- Regenerate this handbook via py documentation/build_handbook.py when changing APIs or workflows.


## Chapter 35: Credits, License and Links


### 35.1 Official Links (Verified from Repository)

- Development Repository: https://github.com/AdityaBisht-Coder/Horizon-development
- Microsoft .NET 8.0 Runtime Download: https://dotnet.microsoft.com/en-us/download/dotnet/8.0
- Inno Setup Official Site: https://www.innosetup.com


### 35.2 Third-Party Open-Source Technologies

| Library / Tool | Role in Horizon Engine |
| --- | --- |
| GLFW 3.4 | Cross-platform window creation, OpenGL context, keyboard/mouse/drop input |
| GLAD | OpenGL 3.3 Core function loader (bundled in external/glad/) |
| Dear ImGui v1.91.9b | Immediate-mode GUI powering Horizon Studio editor panels |
| stb_image.h | Single-header PNG &amp; JPEG decoder (MIT OR Unlicense, Sean Barrett) |
| cgltf.h | Single-header glTF 2.0 &amp; GLB loader (MIT License, Johannes Kuhlmann) |
| .NET CoreCLR (hostfxr) | Dynamic managed runtime hosting C# gameplay scripts |
| Roslyn C# Compiler | Compiles Horizon.Core.dll, Horizon.Runtime.dll, and user scripts |
| Inno Setup 6 | Builds HorizonEngine-0.39.2-Setup.exe Windows installer |
| ReportLab &amp; PyMuPDF | Generates and verifies this Official PDF Handbook |


### 35.3 License (MIT License)

```text
MIT License
Copyright (c) 2026 Horizon Engine contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
```

Thank you for building with Horizon Engine. Keep it lightweight, keep it open, and have fun shipping your game.
