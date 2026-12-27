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
    description: 'Verified directly in Git history, CHANGELOG.md, 14/14 CTest suites, and dist/ outputs.',
    items: [
      {
        version: 'v0.32.0',
        title: 'Viewport Interaction System',
        detail:
          'Pivot-based viewport camera (RMB orbit, MMB pan, wheel zoom, F focus, Home reset), exact Möller–Trumbore ray-based object picking with Ctrl+Click multi-select, interactive Move/Rotate (48-segment rings)/Scale gizmos with brass uniform handle, Local/Global toggle, SnapCfg, strict interaction priority state machine, Escape cancel, and ViewportInteractionTest (14/14 suites).',
      },
      {
        version: 'v0.31.0',
        title: 'Stabilisation, Reliability & Engineering Improvements',
        detail:
          'Pre-edit EditorHistory transactions, Unsaved Changes modal, Load Error popup, PathResolver & AssetRegistry (.hreg GUIDs), C# validate-before-unload hot-reload, spatial-hash physics broadphase, exact Capsule raycast & overlapSphere, hardened decoders, atomic staged exports, Windows installer, and PDF handbook.',
      },
      {
        version: 'v0.30.0',
        title: 'Game Development Platform & Modernization',
        detail:
          'ProjectManager (.hproj templates), BuildPipeline standalone export, CLI flags (--game, --scene, --version), SkyCollectorCS reference project, and standardized build/dist layout.',
      },
      {
        version: 'v0.21–v0.29',
        title: 'PBR Rendering, Physics, Horizon Studio & CoreCLR C# ABI v2',
        detail:
          'Cook-Torrance GGX PBR, PCF directional shadows, Sphere/Capsule colliders, AudioEngine channels, Graphite/Charcoal/Antique Brass/Warm Silver editor identity, dynamic hostfxr .NET hosting, and collectible ALC hot-reload.',
      },
    ],
  },
  {
    id: 'planned',
    title: 'Planned Targets (v0.33.0 – v0.35.0)',
    badge: 'Planned Target · No Date Set',
    tone: 'planned',
    description: 'Synced directly with docs/ROADMAP.md. These milestones are planned engineering targets—not yet implemented.',
    items: [
      {
        version: 'v0.33.0',
        title: 'Asset Pipeline & Content Creation',
        detail: 'Make day-to-day asset importing, previewing, organizing, and editing practical without bloat.',
        bullets: [
          'PNG/JPG texture support alongside existing BMP, TGA, and PPM decoders',
          'glTF 2.0 importing preserving existing .obj support',
          'Asset thumbnails and previews inside the Asset Browser',
          'Drag-and-drop asset placement into the 3D scene viewport',
          'Asset dependency tracking in asset_registry.hreg',
          'Material editing improvements in the Inspector',
          'Enhanced reimport and missing-asset diagnostics',
        ],
      },
      {
        version: 'v0.34.0',
        title: 'Physics, Gameplay & Runtime',
        detail: 'Strengthen simulation fidelity, collision authoring, and editor-to-runtime state isolation.',
        bullets: [
          'Improved rigid-body physics stability and response',
          'Oriented box (OBB) colliders alongside AABB, Sphere, and Capsule',
          'Refined collision layers and masks UI and filtering',
          'Trigger events (Enter / Stay / Exit) for C# and native listeners',
          'Better audio and gameplay integration',
          'Play-in-Editor and reliable Stop/Restart restoration',
          'Strict runtime/editor state isolation',
          'C# gameplay API improvements',
        ],
      },
      {
        version: 'v0.35.0',
        title: 'Professional Editor & Developer Experience',
        detail: 'Elevate Horizon Studio with dockable workspace ergonomics, profiling, and export validation.',
        bullets: [
          'Resizable and dockable panels (ImGui docking branch evaluation)',
          'Better hierarchy and grouping workflows',
          'Multi-object Inspector improvements',
          'C# debugging diagnostics and error reporting',
          'CPU/GPU profiling improvements',
          'Build configurations and export presets',
          'Additional project templates',
          'Automated pre-export project validation',
        ],
      },
    ],
  },
  {
    id: 'longterm',
    title: 'Deferred & Long-Term Possibilities',
    badge: 'Exploratory',
    tone: 'partial',
    description: 'Explicitly deferred beyond v0.35.0 to keep Horizon lightweight and focused.',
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
