export type FeatureStatus = 'implemented' | 'partial' | 'planned';

export interface FeatureItem {
  name: string;
  status: FeatureStatus;
  summary: string;
  useCase: string;
}

export interface FeatureCategory {
  id: string;
  title: string;
  description: string;
  items: FeatureItem[];
}

export const FEATURE_CATEGORIES: FeatureCategory[] = [
  {
    id: 'core',
    title: '1. Core Architecture',
    description: 'Clean C++20 modular foundation with explicit lifecycle stages and zero bloated runtimes.',
    items: [
      {
        name: 'Explicit EngineInitStage Lifecycle',
        status: 'implemented',
        summary: 'Tracks startup sequentially across Window, GLAD, ImGui, FBO, Renderer, Audio, and Scene; rolls back in strict reverse order on partial failure.',
        useCase: 'Prevents crashes, double-free errors, and invalid backend shutdowns during startup failures.',
      },
      {
        name: 'Unified Editor & Standalone Runtime',
        status: 'implemented',
        summary: 'The same Horizon.exe runs Horizon Studio or launches directly into playable mode via --game <project.hproj>.',
        useCase: 'Guarantees F5 Play Mode matches exported game behavior.',
      },
      {
        name: 'Logger & Profiler',
        status: 'implemented',
        summary: 'Timestamped Console logging plus FPS, frame time min/avg/max, draw calls, triangles, dropped point lights, and PhysicsStats.',
        useCase: 'Spot frame spikes and physics or lighting bottlenecks on integrated GPUs.',
      },
    ],
  },
  {
    id: 'rendering',
    title: '2. Rendering',
    description: 'OpenGL 3.3 Core graphics pipeline tailored for integrated GPUs while supporting PBR materials.',
    items: [
      {
        name: 'Cook-Torrance GGX PBR & Presets',
        status: 'implemented',
        summary: 'Metallic/roughness/AO shading with screen-space dFdx/dFdy normal mapping, emissive, ACES tone mapping, skybox, and sorted alpha transparency across Low/Medium/High presets.',
        useCase: 'Gives stylized brass, stone, and metal surfaces crisp depth while Low mode keeps older hardware fast.',
      },
      {
        name: 'Directional Shadow Mapping (PCF 3×3)',
        status: 'implemented',
        summary: 'Depth-only FBO shadows (1024px Medium, 2048px High) with camera-forward frustum focus and texel snapping to reduce shimmering.',
        useCase: 'Grounds floating platforms and players cleanly in 3D space.',
      },
      {
        name: 'Point Lights (Max 8 Active)',
        status: 'partial',
        summary: 'Supports up to 8 active point lights simultaneously (0 Low, 4 Medium, 8 High). Excess lights are tracked via RenderStats::droppedPointLights.',
        useCase: 'Illuminates indoor rooms, pickups, and hazards with clear Profiler warnings when over budget.',
      },
      {
        name: 'Single-Pass Soft Glow',
        status: 'partial',
        summary: 'Optional lightweight bright-threshold lift in the PBR fragment shader. Full multi-pass HDR separable Gaussian blur bloom is NOT implemented.',
        useCase: 'Adds subtle bright-surface pop without the GPU cost of multi-pass HDR targets.',
      },
    ],
  },
  {
    id: 'scene',
    title: '3. Scene Management',
    description: 'Human-readable scene storage with atomic writes and safe entity lifetimes.',
    items: [
      {
        name: 'World & Tombstone Entity IDs',
        status: 'implemented',
        summary: 'Entities use stable uint64_t IDs. Deleted IDs enter World::destroyedIds so new entities never alias destroyed handles.',
        useCase: 'Protects C# scripts and editor operations from stale-reference bugs.',
      },
      {
        name: 'Parent–Child Hierarchy & Prefabs',
        status: 'implemented',
        summary: 'parentId transform inheritance (safe depth limit 32) with safe unparenting on delete, plus reusable .hprefab save/spawn.',
        useCase: 'Assemble multi-part props and stamp repeatable coins, crates, or hazards across scenes.',
      },
      {
        name: 'Atomic HORIZON_SCENE 2 Serialization',
        status: 'implemented',
        summary: 'Saves via temporary file + rename while remaining compatible with legacy HORIZON_SCENE 1 files.',
        useCase: 'Prevents half-written or corrupted scene files on crashes.',
      },
    ],
  },
  {
    id: 'physics',
    title: '4. Physics',
    description: 'Lightweight deterministic simulation built for compact 3D games.',
    items: [
      {
        name: 'Spatial-Hash Grid Broadphase',
        status: 'implemented',
        summary: 'Uniform spatial grid (default cell size 4.0) with sorted pair deduplication and fallback list for oversized bodies (>64 cells).',
        useCase: 'Avoids unrestricted O(n²) collision checks on scenes with many spread-out objects.',
      },
      {
        name: 'Box, Sphere & Capsule Colliders',
        status: 'implemented',
        summary: 'Static, Dynamic, and Kinematic bodies, triggers, 32-bit collision layers/masks, exact raycast() (incl. Capsule shaft & caps), and exact overlapSphere().',
        useCase: 'Supports floors, falling crates, rounded pickups, player capsules, and trigger zones.',
      },
      {
        name: 'Oriented Bounding Boxes (OBB) & Joints',
        status: 'planned',
        summary: 'Box colliders are currently axis-aligned (AABB) only. Angular velocity, torque, and joints are not implemented.',
        useCase: 'Planned future physics expansion; use Sphere/Capsule colliders where rounded contact is needed.',
      },
    ],
  },
  {
    id: 'audio',
    title: '5. Audio',
    description: 'Zero-bloat sound playback via Windows Multimedia (winmm).',
    items: [
      {
        name: 'Channels & Built-In Synthesized Clips',
        status: 'implemented',
        summary: 'Independent SFX, Music, and UI channel volume/mute under master volume, plus built-in click, jump, coin, hit, win, and lose tones.',
        useCase: 'Test interactive gameplay audio immediately without sourcing external files.',
      },
      {
        name: 'Uncompressed PCM .wav Import',
        status: 'implemented',
        summary: 'Loads .wav files from disk or drag-and-drop. MP3, OGG, and FLAC are not supported.',
        useCase: 'Play custom sound effects and background loops.',
      },
      {
        name: '3D Positional Audio / DSP',
        status: 'planned',
        summary: 'Current playback is 2D stereo/mono without distance attenuation, Doppler, or reverb.',
        useCase: 'Future audio subsystem milestone.',
      },
    ],
  },
  {
    id: 'assets',
    title: '6. Asset Management',
    description: 'Project-relative, GUID-backed asset pipeline introduced in v0.31.0.',
    items: [
      {
        name: 'PathResolver & AssetRegistry (.hreg)',
        status: 'implemented',
        summary: 'Normalizes Windows slashes, rejects .. directory traversal, migrates legacy in-project absolute paths, and assigns stable FNV-1a GUIDs.',
        useCase: 'Keeps projects portable across machines and prevents duplicate filename collisions (e.g. terrain/stone.bmp vs buildings/stone.tga).',
      },
      {
        name: 'Hardened OBJ, BMP, TGA & PPM Loaders',
        status: 'implemented',
        summary: 'Zero-dependency decoders with 8192 px / 128 MB limits, overflow guards, TGA horizontal-origin fix, and strict RLE validation.',
        useCase: 'Safely imports assets and rejects malformed files without crashing. PNG/JPG/FBX/glTF are NOT implemented.',
      },
      {
        name: 'Reimport & GPU Cache Invalidation',
        status: 'implemented',
        summary: 'Reimport Changed detects disk edits and bumps TextureData::generation so the Renderer updates GPU textures cleanly.',
        useCase: 'Iterate on textures externally without restarting Horizon Studio.',
      },
    ],
  },
  {
    id: 'editor',
    title: '7. Horizon Studio Editor',
    description: 'Responsive Dear ImGui v1.91.9b IDE styled in Graphite, Charcoal, Antique Brass, and Warm Silver.',
    items: [
      {
        name: 'Pre-Edit Undo/Redo Transactions',
        status: 'implemented',
        summary: 'Captures true pre-edit state on drag start and commits one snapshot per drag (max 48) across transforms and Inspector components.',
        useCase: 'Undo/Redo (Ctrl+Z / Ctrl+Y) reliably restores exact prior values without spamming snapshots.',
      },
      {
        name: 'Unsaved Changes & Load Error Guards',
        status: 'implemented',
        summary: 'Prompts Save / Don’t Save / Cancel on dirty scene switches or exit; shows explicit Load Error popups instead of silent demo fallbacks.',
        useCase: 'Prevents accidental loss of work.',
      },
      {
        name: 'Viewport Camera & Exact Ray Picking',
        status: 'implemented',
        summary: 'Pivot-based camera (RMB orbit clamped ±89°, MMB pan, wheel zoom, F focus, Home reset—hover never rotates) plus Gauss-Jordan unprojection and double-sided Möller–Trumbore ray-vs-triangle picking with meshless light proxies and Ctrl+Click multi-select.',
        useCase: 'Navigate effortlessly and click directly on visible 3D objects synchronized with Hierarchy & Inspector.',
      },
      {
        name: '3D Move, Rotate & Scale Gizmos',
        status: 'implemented',
        summary: 'Move shafts with 4-fin cones, full 48-segment Rotate rings with tangent drag, Scale end-cubes plus Antique Brass uniform center handle (or Shift), distance-adaptive sizing, Local/Global toggle, SnapCfg (0.5 / 15° / 0.1), Escape cancel, and single-entry multi-object undo.',
        useCase: 'Manipulate single or multiple selected entities precisely inside Scene View.',
      },
      {
        name: 'Dear ImGui Docking Branch',
        status: 'planned',
        summary: 'Uses ImGui v1.91.9b master branch (no docking branch) with persistent split panes (editor_layout.ini). Resizable/dockable panels are planned for v0.35.0.',
        useCase: 'Keep Hierarchy, Viewport, Inspector, and bottom drawer arranged cleanly across restarts.',
      },
    ],
  },
  {
    id: 'cpp',
    title: '8. C++ Development',
    description: 'Transparent C++20 codebase building cleanly with MSVC /W4 and CMake.',
    items: [
      {
        name: 'Modular Headers & Automated Tests',
        status: 'implemented',
        summary: 'Clean include/horizon/ boundaries, CMake FetchContent/offline deps, and 14 automated CTest suites (optional .NET guard for ScriptingTest).',
        useCase: 'Fork, learn, or extend engine systems with fast regression feedback.',
      },
    ],
  },
  {
    id: 'csharp',
    title: '9. C# Scripting',
    description: 'Genuine .NET 8+ CoreCLR hosting separated cleanly by C-ABI v2.',
    items: [
      {
        name: 'Safe Horizon.Core.dll SDK',
        status: 'implemented',
        summary: 'Entity, Transform, Material (Color, Metallic, Roughness), PhysicsBody, GameBehaviour lifecycle, Input, Time, Debug, Audio channels, Physics.Raycast, and Scene queries.',
        useCase: 'Write expressive, type-safe gameplay without touching raw C++ pointers.',
      },
      {
        name: 'Validate-Before-Unload Hot-Reload',
        status: 'implemented',
        summary: 'Loads candidate DLLs from MemoryStream inside a collectible AssemblyLoadContext before unloading the previous ALC, preserving serialized fields.',
        useCase: 'A broken recompile never tears down your currently running scripts.',
      },
      {
        name: '4-Tier Compiler Discovery & .csproj',
        status: 'implemented',
        summary: 'Searches explicit override → HORIZON_CSC/CSC → VS Build Tools Roslyn csc.exe → .NET SDK csc.dll. Generates .csproj for external IDEs.',
        useCase: 'Edit scripts in VS Code, Visual Studio, or Rider with portable PDBs.',
      },
      {
        name: 'Built-In Breakpoint Debugger & Mouse/Gamepad C# API',
        status: 'planned',
        summary: 'No integrated debugger inside Horizon Studio. Play Mode forwards WASD, Arrow Keys, and Space into C# scripts.',
        useCase: 'Attach external debuggers via /debug:portable PDBs for stepping through C#.',
      },
    ],
  },
  {
    id: 'export',
    title: '10. Build & Export Pipeline',
    description: 'Dependable, portable standalone Windows exports.',
    items: [
      {
        name: 'Profile-Aware Atomic Staged Export',
        status: 'implemented',
        summary: 'Development selects build/development/Horizon.exe; Release selects build/release/Horizon.exe. Stages in .staging-*, verifies all files, writes export_manifest.txt & quoted RunGame.bat, and promotes only on success.',
        useCase: 'Eliminates partial broken exports and handles paths with spaces and nested assets/.',
      },
      {
        name: 'Strict Script & Runtime Validation',
        status: 'implemented',
        summary: 'Missing configured SCRIPT_ASSEMBLY DLLs fail export validation loudly rather than silently producing an unplayable build.',
        useCase: 'Catches missing dependencies before you share a build.',
      },
    ],
  },
];
