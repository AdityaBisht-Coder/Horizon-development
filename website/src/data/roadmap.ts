export interface RoadmapGroup {
  id: 'completed' | 'planned' | 'longterm';
  title: string;
  badge: string;
  tone: 'ok' | 'partial' | 'planned';
  description: string;
  items: { version?: string; title: string; detail: string; bullets?: string[] }[];
}

export const ROADMAP_GROUPS: RoadmapGroup[] = [
  {
    id: 'completed',
    title: 'Completed Milestones',
    badge: 'Shipped',
    tone: 'ok',
    description: 'Verified directly in Git history, CHANGELOG.md, 19/19 CTest suites, and dist/ outputs.',
    items: [
      {
        version: 'v0.39.2',
        title: 'Critical Reliability Hotfix, Website & Handbook Modernization',
        detail:
          'Transactional ProjectManager::openProjectTransactional() + AssetManager::swap() fix in Editor::openProjectByPath() preventing false-positive project opens, stale state mixing, or demo fallbacks when startup scenes fail to load; ProjectOpenHotfixTest (19/19 suites); modernized website and Official Handbook v0.39.2.',
      },
      {
        version: 'v0.37.0',
        title: 'Stability, Reliability & Release Quality',
        detail:
          'Atomic .hproj and editor_layout.ini saves, project name & path traversal validation, clean full-state reset on project switch, synchronized MaterialUndoPatch disk+cache+World undo/redo, AssetRegistry duplicate GUID/path rejection, Profiler initial Min 0.00 ms fix, automated --run-benchmarks 5-scenario hardware benchmark export, and StabilityV37Test (18/18 suites).',
      },
      {
        version: 'v0.36.0',
        title: 'Advanced Profiler & Performance Monitoring',
        detail:
          'Async non-blocking OpenGL 3.3 Core GL_TIME_ELAPSED query ring (GpuTimerRing), 2×2 real-time Profiler graphs (FPS, CPU ms, GPU ms, Win32 Working Set MB), GL state/texture binding cache, 5 reproducible Benchmark scenarios with CSV/JSON export, 5 persisted performance presets (Very Low–Custom with render scale), and ProfilerAdvancedTest (17/17 suites).',
      },
      {
        version: 'v0.35.0',
        title: 'Professional Material Editor',
        detail:
          'Reusable .hmat material asset format (HORIZON_MATERIAL 1), dedicated Materials tab with live isolated OpenGL 3.3 FBO preview (Sphere/Cube/Plane), live texture thumbnails with missing-file warnings, shared live propagation, GLB sub-mesh isolation, MAT_REF scene serialization with inline fallback, and MaterialAssetTest (16/16 suites).',
      },
      {
        version: 'v0.34.2',
        title: 'Embedded GLB Texture Pipeline Fix',
        detail:
          'Embedded GLB bufferView & base64 data: URI texture decoding (PNG/JPEG/BMP/TGA/PPM), MIME & magic-byte sniffing, split metallicRoughnessTexture channels, #node:<idx> sub-mesh caching, portable assets/imported/ extraction, and one-shot missing-texture warnings.',
      },
      {
        version: 'v0.34.1',
        title: 'Performance Fix & Welcome Screen',
        detail:
          'Cached Asset Browser index cutting 2,000-file idle CPU by 61.3%, zero-allocation light uniform arrays, paused 3D passes on Welcome Screen, EditorPreferences, recent projects with missing detection, and native Win32 .hproj picker.',
      },
      {
        version: 'v0.34.0',
        title: 'Complete Asset Pipeline',
        detail:
          'Dedicated 3-pane Asset Browser, real OpenGL texture thumbnails, interactive 3D wireframe model preview, viewport drag-and-drop, PNG/JPEG (stb_image.h), glTF 2.0/GLB (cgltf.h), Asset Registry v2, and verified project relocation portability.',
      },
      {
        version: 'v0.33.0',
        title: 'Editor Refinement',
        detail:
          'Interactive 5 px resizable splitters, versioned editor_layout.ini (HORIZON_LAYOUT 1), recursive tree Hierarchy with drag-and-drop parenting & cycle prevention, inline F2 rename, Shift+Click range select, multi-object mixed-value Inspector, and guarded shortcuts.',
      },
      {
        version: 'v0.32.0',
        title: 'Viewport Interaction System',
        detail:
          'Pivot-based viewport camera (RMB orbit, MMB pan, wheel zoom, F focus, Home reset), exact Möller–Trumbore ray-based object picking with Ctrl+Click multi-select, interactive Move/Rotate/Scale gizmos, Local/Global toggle, SnapCfg, and Escape cancel.',
      },
      {
        version: 'v0.31.0',
        title: 'Stabilisation, Reliability & Engineering Improvements',
        detail:
          'Pre-edit EditorHistory transactions, Unsaved Changes modal, Load Error popup, PathResolver & AssetRegistry (.hreg GUIDs), C# validate-before-unload hot-reload, spatial-hash physics broadphase, exact Capsule raycast & overlapSphere, hardened decoders, and atomic staged exports.',
      },
      {
        version: 'v0.30.0',
        title: 'Game Development Platform & Modernization',
        detail:
          'ProjectManager (.hproj templates), BuildPipeline standalone export, CLI flags (--game, --scene, --version), SkyCollectorCS reference project, and standardized build/dist layout.',
      },
    ],
  },
  {
    id: 'planned',
    title: 'Upcoming Targets',
    badge: 'Planned · No Date Set',
    tone: 'planned',
    description: 'Potential future engineering priorities synced with docs/ROADMAP.md.',
    items: [
      {
        title: 'Physics & Gameplay Authoring',
        detail: 'Oriented box (OBB) colliders, Enter/Stay/Exit trigger events, refined collision layer UI, and additional C# gameplay helpers.',
      },
      {
        title: 'Runtime & Export Polish',
        detail: 'Additional project templates, automated pre-export project validation, and optional C# script debugging improvements.',
      },
    ],
  },
  {
    id: 'longterm',
    title: 'Deferred & Long-Term Possibilities',
    badge: 'Exploratory',
    tone: 'partial',
    description: 'Explicitly deferred to keep Horizon lightweight and focused on integrated graphics compatibility.',
    items: [
      {
        title: 'Runtime 2D HUD & Cross-Platform Distribution',
        detail:
          'Lightweight in-game HUD/text overlays, Linux/macOS binary builds, and Authenticode code signing for public Windows installers.',
      },
      {
        title: 'Advanced Authoring Systems',
        detail:
          'Skeletal animation, full constraint solvers (ragdolls/vehicles), multi-pass HDR post-processing stacks, and 3D spatial audio/DSP graphs.',
      },
    ],
  },
];
