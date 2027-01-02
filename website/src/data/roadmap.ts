export interface RoadmapGroup {
  id: 'completed' | 'planned' | 'longterm';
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
    description: 'Verified directly in Git history, CHANGELOG.md, and CTest targets through v0.39.2.',
    items: [
      {
        version: 'v0.39.2',
        title: 'Jolt Physics Runtime Connection & Vehicle Dynamics',
        detail:
          'Isolated PIMPL Jolt v5.7.0 dispatch in ScriptEngine, --physics horizon|jolt CLI flag, Editor backend selector, anti-roll bar unit fix, low-speed slip regularization, and JoltRuntimeTest.',
      },
      {
        version: 'v0.39.1',
        title: 'Jolt Physics v5.7.0 Prototype & Evaluation',
        detail:
          'Pinned Jolt Physics v5.7.0 (MIT) behind HORIZON_ENABLE_JOLT=ON, BVH MeshShape road collision, multi-surface friction, JoltPhysicsTest, and A/B benchmarks.',
      },
      {
        version: 'v0.39.0',
        title: '120 Hz Vehicle Physics & C-ABI v4',
        detail:
          'Dedicated VehiclePhysics module, .hveh configs, 120 Hz fixed-step accumulator, append-only C-ABI v4 Vehicle telemetry APIs, and VehiclePhysicsV390Test.',
      },
      {
        version: 'v0.38.0',
        title: 'Rendering & Environment Foundations',
        detail:
          'GPU InstancedGroup rendering, Gribb–Hartmann frustum culling, multi-level LODGroup with hysteresis, atmospheric FogSettings, and RenderingV380Test.',
      },
      {
        version: 'v0.37.5',
        title: 'HDR Environment & Material Fixes',
        detail:
          'Radiance .hdr equirectangular skybox decoding, roughness/Fresnel environment reflections, specular-glossiness fix, and EnvV375Test.',
      },
      {
        version: 'v0.37.4',
        title: 'Multi-Voice 3D Audio & Memory Optimization',
        detail:
          '32-voice stereo 44.1 kHz WaveOut mixer with 3D spatial attenuation/panning, Windows Media Foundation decoding (.mp3/.m4a/.aac/.wma/.flac), lazy mesh buffers, and AudioAndMemoryV374Test.',
      },
      {
        version: 'v0.37.3',
        title: 'AnimationSystem & C# Camera/Input APIs (ABI v3)',
        detail:
          'Quaternion keyframe playback, GltfAnimationLoader, SkinData CPU skinning, ProceduralAnimation helpers, C# Camera/mouse/axis APIs, and AnimationAndCameraV373Test.',
      },
      {
        version: 'v0.37.2',
        title: 'GLB Importer & Rendering Reliability',
        detail:
          'Exact node->matrix TRS decomposition, KHR_materials_pbrSpecularGlossiness conversion, alpha modes/cutout shadows, emissive & occlusion maps, and GltfV372Test.',
      },
      {
        version: 'v0.37.0–v0.37.1',
        title: 'Stability & Transactional Project Opening',
        detail:
          'Atomic .hproj/layout saves, ProjectManager::openProjectTransactional() rollback, MaterialUndoPatch synced undo/redo, --run-benchmarks export, StabilityV37Test, and ProjectOpenHotfixTest.',
      },
      {
        version: 'v0.32.0–v0.36.0',
        title: 'Viewport, Assets, Material Editor & GPU Profiler',
        detail:
          'Möller–Trumbore ray picking, Move/Rotate/Scale gizmos, split panes, 3-pane Asset Browser (cgltf/stb_image), .hmat Materials tab with live FBO preview, and async GL_TIME_ELAPSED Profiler.',
      },
    ],
  },
  {
    id: 'planned',
    title: 'Active Focus — v0.40.0 Modernization',
    badge: 'In Progress',
    tone: 'partial',
    description: 'Synced directly with docs/ROADMAP.md. No promised release dates.',
    items: [
      {
        title: 'Documentation, Governance & CI Reliability',
        detail:
          'Modular docs portal, Doxygen C++ & DocFX C# API references, Official Technical Handbook 2.0, governance templates, and clean-checkout Windows CI validation.',
      },
      {
        title: 'Public Website & README Alignment',
        detail:
          'Unified Horizon Interactive identity, accurate v0.39.2 feature descriptions, genuine Horizon Studio captures, and direct links to verified GitHub Release assets.',
      },
    ],
  },
  {
    id: 'longterm',
    title: 'Unscheduled Future Targets',
    badge: 'Exploratory',
    tone: 'planned',
    description: 'Deferred until core stability and documentation milestones are completed.',
    items: [
      {
        title: 'Editor Animation & Post-Processing Wiring',
        detail:
          'Connecting AnimationSystem CPU skinning and keyframe playback into Horizon Studio and the main Renderer draw path, plus evaluating multi-pass HDR post-processing (bloom, SSAO, CSM, SSR).',
      },
      {
        title: 'Cross-Platform, Tooling & Audio Decoders',
        detail:
          'Visual 2D HUD/UI layout tooling, C# debugging workflow improvements, Linux/macOS build validation, Ogg Vorbis decoding, and Authenticode code signing for Windows installers.',
      },
    ],
  },
];
