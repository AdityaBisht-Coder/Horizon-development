export interface RoadmapGroup {
  id: 'completed' | 'active' | 'planned' | 'longterm';
  title: string;
  badge: string;
  tone: 'ok' | 'partial' | 'planned';
  description: string;
  items: { version?: string; title: string; detail: string }[];
}

export const ROADMAP_GROUPS: RoadmapGroup[] = [
  {
    id: 'completed',
    title: 'Completed Milestones',
    badge: 'Shipped',
    tone: 'ok',
    description: 'Verified directly in Git history, CHANGELOG.md, CTest suites, and dist/ outputs.',
    items: [
      {
        version: 'v0.31.0',
        title: 'Stabilisation, Reliability & Engineering Improvements',
        detail:
          'Pre-edit EditorHistory transactions, Unsaved Changes modal, Load Error popup, PathResolver & AssetRegistry (.hreg GUIDs), C# validate-before-unload hot-reload, spatial-hash physics broadphase, exact Capsule raycast & overlapSphere, hardened decoders, atomic staged exports, Windows Inno Setup installer, and 56-page PDF handbook.',
      },
      {
        version: 'v0.30.0',
        title: 'Game Development Platform & Modernization',
        detail:
          'ProjectManager (.hproj templates), BuildPipeline standalone export, CLI flags (--game, --scene, --version), SkyCollectorCS reference project, and standardized build/dist layout.',
      },
      {
        version: 'v0.29.0',
        title: 'C# Scripting Evolution (C-ABI v2)',
        detail:
          'Material/Physics.Raycast/AudioChannel C# APIs, Roslyn diagnostic parsing, portable PDB generation, 4 script templates, and .csproj generation.',
      },
      {
        version: 'v0.27–v0.28',
        title: 'OpenGL 3.3 PBR Rendering & Physics Expansion',
        detail:
          'Cook-Torrance GGX PBR, directional PCF shadows, procedural skybox, ACES tone mapping, Sphere/Capsule colliders, 32-bit layers/masks, InputMap, Prefabs, and AudioEngine channels.',
      },
      {
        version: 'v0.21–v0.26',
        title: 'Horizon Studio Overhaul & CoreCLR C# Hosting',
        detail:
          'Graphite/Charcoal/Antique Brass/Warm Silver identity, split-pane IDE shell, dynamic hostfxr .NET hosting, collectible ALC hot-reload, and HORIZON_SCENE 2 serialization.',
      },
    ],
  },
  {
    id: 'active',
    title: 'Currently In Verification / Hardening',
    badge: 'Active Focus',
    tone: 'partial',
    description: 'Implemented in v0.31.0 and awaiting interactive desktop/GPU or clean-VM checks.',
    items: [
      {
        title: 'Interactive GUI & GPU Walkthrough',
        detail:
          'Manual verification on display-equipped Windows PCs for mouse-driven gizmo drags, ImGui modals, keyboard focus guards, directional shadow shimmering, and audible winmm output.',
      },
      {
        title: 'Clean-VM Installer Verification',
        detail:
          'Interactive testing of the missing-.NET dialog, desktop shortcut toggle, Finish Launch Horizon Studio option, and editor_layout.ini uninstall prompt on a VM without .NET 8+.',
      },
    ],
  },
  {
    id: 'planned',
    title: 'Planned Engineering Directions',
    badge: 'No Date Set',
    tone: 'planned',
    description: 'Prioritized candidates documented in v0.31.0 limitations—not yet implemented.',
    items: [
      {
        title: 'Multi-Pass HDR Separable Bloom',
        detail: 'Upgrade the single-pass Soft Glow lift to a genuine bright-pass + separable Gaussian blur composite pipeline.',
      },
      {
        title: 'Oriented Bounding Box (OBB) Colliders',
        detail: 'Support rotated box collision detection without sacrificing lightweight performance or scene compatibility.',
      },
      {
        title: 'Viewport Click-to-Select Ray Picking',
        detail: 'Allow clicking directly on meshes in Scene View to select them in addition to the Hierarchy sidebar.',
      },
      {
        title: 'Expanded Image & Model Formats',
        detail: 'Evaluate lightweight zero-bloat decoders (such as PNG) while maintaining decoder security hardening.',
      },
    ],
  },
  {
    id: 'longterm',
    title: 'Long-Term Possibilities',
    badge: 'Exploratory',
    tone: 'planned',
    description: 'Exploratory ideas consistent with Horizon’s lightweight, open-source vision.',
    items: [
      {
        title: 'Runtime 2D HUD / Score Overlay System',
        detail: 'Simple lightweight in-game text/HUD rendering so games no longer rely on Console logs for scores.',
      },
      {
        title: 'Expanded C# Input & Audio APIs',
        detail: 'Mouse/gamepad polling in C# scripts and 3D positional audio exploration.',
      },
      {
        title: 'Dear ImGui Docking Evaluation & Code-Signed Releases',
        detail: 'Evaluate migrating to the ImGui docking branch and signing public Windows installers.',
      },
    ],
  },
];
