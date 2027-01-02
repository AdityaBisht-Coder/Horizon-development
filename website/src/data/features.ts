export type FeatureStatus = 'implemented' | 'partial' | 'planned';

export interface FeatureItem {
  name: string;
  status: FeatureStatus;
  summary: string;
  whyItMatters: string;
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
    title: 'Core Runtime & Diagnostics',
    description: 'Explicit C++20 subsystem ownership with deterministic initialization and real hardware profiling.',
    items: [
      {
        name: 'EngineInitStage Lifecycle',
        status: 'implemented',
        summary: 'Owns subsystems explicitly by value in Engine and advances through 12 initialization stages (WindowReady → FullyInitialized) with reverse-order teardown on failure.',
        whyItMatters: 'Eliminates hidden global singletons and prevents partial-startup crashes or leaked backend handles.',
      },
      {
        name: 'Unified Editor & Runtime Binary',
        status: 'implemented',
        summary: 'A single Horizon.exe runs Horizon Studio or launches standalone projects directly via --game <project.hproj>, --scene, or --physics horizon|jolt.',
        whyItMatters: 'Play Mode (F5) and exported builds execute the exact same rendering, physics, audio, and scripting code path.',
      },
      {
        name: 'Async GPU Profiler & Benchmarks',
        status: 'implemented',
        summary: 'Non-blocking OpenGL 3.3 Core GL_TIME_ELAPSED query ring (GpuTimerRing), 2×2 live FPS/CPU/GPU/RAM graphs, 5 performance presets, and --run-benchmarks CSV/JSON export.',
        whyItMatters: 'Separates Shadow and Main GPU timings without stalling the driver pipeline, even on integrated GPUs.',
      },
    ],
  },
  {
    id: 'rendering',
    title: 'Rendering, Materials & Lighting',
    description: 'OpenGL 3.3 Core PBR pipeline built to look sharp while staying responsive on integrated graphics.',
    items: [
      {
        name: 'Cook-Torrance GGX PBR & .hmat Assets',
        status: 'implemented',
        summary: 'Metallic/roughness/AO shading, screen-space normal mapping, emissive/occlusion maps, alpha modes (OPAQUE/MASK/BLEND), double-sided support, KHR_materials_pbrSpecularGlossiness conversion, and reusable HORIZON_MATERIAL 1 (.hmat) assets.',
        whyItMatters: 'Matches modern glTF 2.0 material workflows while allowing shared live edits across scenes with isolated FBO previews.',
      },
      {
        name: 'HDR Environment & Atmospheric Fog',
        status: 'implemented',
        summary: 'Radiance .hdr equirectangular skybox decoding with ACES filmic tone mapping, roughness/Fresnel environment reflections, and FogSettings (None/Linear/Exp/Exp2 with height falloff and horizon blend).',
        whyItMatters: 'Grounds outdoor scenes with believable depth cues and reflections using standard environment maps.',
      },
      {
        name: 'GPU Instancing, Frustum Culling & LOD',
        status: 'implemented',
        summary: 'InstancedGroup per-instance transform/tint batches (shadow + main pass), Gribb–Hartmann 6-plane frustum culling with Arvo AABB bounds, and multi-level LODGroup selection with hysteresis and optional material overrides.',
        whyItMatters: 'Renders dense scenes such as thousands of trees and grass tufts in a handful of draw calls on integrated GPUs.',
      },
      {
        name: 'Single-Map Directional Shadows & Point Lights',
        status: 'partial',
        summary: 'Texel-snapped directional depth FBO (1024px Medium / 2048px High) with 3×3 PCF filtering and up to 8 active point lights (excess reported via RenderStats::droppedPointLights).',
        whyItMatters: 'Keeps shadow memory predictable on modest hardware; cascaded shadow maps (CSM) are not yet in the core renderer.',
      },
      {
        name: 'Single-Pass Soft Glow',
        status: 'partial',
        summary: 'Lightweight bright-threshold lift inside the PBR fragment shader. Multi-pass separable HDR Gaussian bloom, SSAO, and SSR are not yet integrated into the core Renderer.',
        whyItMatters: 'Provides gentle emissive highlight separation without expensive full-screen ping-pong render targets.',
      },
    ],
  },
  {
    id: 'physics',
    title: 'Physics & Vehicle Dynamics',
    description: 'Dual-backend architecture keeping lightweight built-in collisions as default alongside Jolt Physics v5.7.0.',
    items: [
      {
        name: 'Horizon Physics (Default Backend)',
        status: 'implemented',
        summary: 'Uniform spatial-hash broadphase, Box (AABB), Sphere, and Capsule colliders, triggers, 32-bit layer masks, raycast(), raycastMeshes(), and overlapSphere().',
        whyItMatters: 'Zero-overhead deterministic collision queries for compact 3D games and editor play testing.',
      },
      {
        name: 'Jolt Physics v5.7.0 Integration',
        status: 'implemented',
        summary: 'Compiled ON by default (HORIZON_ENABLE_JOLT=ON, MIT License) behind an isolated PIMPL adapter (zero Jolt headers leaked into public APIs). Selectable via --physics jolt or the Editor selector.',
        whyItMatters: 'Adds BVH triangle MeshShape road/terrain collision, multi-surface friction, active-edge seam robustness, and rock-solid resting stability.',
      },
      {
        name: '120 Hz Vehicle Physics Module',
        status: 'implemented',
        summary: 'Dedicated VehiclePhysics subsystem and Jolt wheeled vehicle integration with Pacejka-style tire grip, anti-roll bars, ABS, FWD/RWD/AWD drivetrains, .hveh configs, and telemetry exposed via C-ABI v4.',
        whyItMatters: 'Drives realistic vehicle simulation directly from a fixed 120 Hz physics accumulator with zero Jolt types exposed to C# scripts.',
      },
      {
        name: 'Editor-Side OBB & Constraint Authoring',
        status: 'planned',
        summary: 'Built-in PhysicsWorld box colliders remain axis-aligned AABBs; general-purpose ragdoll/joint authoring UI in Horizon Studio is not yet implemented.',
        whyItMatters: 'Use Jolt backend or rounded Sphere/Capsule colliders where rotated rigid-body contact is required.',
      },
    ],
  },
  {
    id: 'audio',
    title: 'Audio Architecture',
    description: 'Multi-voice 3D spatial software mixing built in, with optional compile-time FMOD Studio support.',
    items: [
      {
        name: '32-Voice WaveOut 3D Mixer',
        status: 'implemented',
        summary: 'Stereo 44.1 kHz software mixer (winmm) with independent SFX/Music/UI channels, looping, pitch resampling (0.1×–4.0×), voice stealing, tanh soft limiting, and 3D spatial attenuation/panning.',
        whyItMatters: 'Delivers simultaneous spatialized game audio out of the box with zero proprietary runtime dependencies.',
      },
      {
        name: 'PCM WAV & Windows Media Foundation',
        status: 'implemented',
        summary: 'Decodes uncompressed PCM .wav plus .mp3, .m4a, .aac, .wma, and .flac via Windows Media Foundation on Win32, with deduplicated memory buffers.',
        whyItMatters: 'Lets Windows projects import standard music and SFX formats directly without extra external codecs (.ogg is not yet supported).',
      },
      {
        name: 'Optional FMOD Studio Adapter',
        status: 'partial',
        summary: 'FmodAudioBackend compiles behind -DHORIZON_ENABLE_FMOD=ON (OFF by default) using a user-supplied FMOD Studio API SDK. Proprietary FMOD binaries are never bundled.',
        whyItMatters: 'Allows commercial or licensed projects to opt into bank-driven FMOD workflows while keeping the public engine pure MIT.',
      },
    ],
  },
  {
    id: 'animation',
    title: 'Animation & World Systems',
    description: 'Modular C++ libraries ready for custom runners and automated tests, honestly distinguishing core Editor wiring.',
    items: [
      {
        name: 'AnimationSystem & glTF Loader',
        status: 'partial',
        summary: 'Implements Quat math, Step/Linear/CubicSpline interpolation, AnimationPlayer (loop, speed, seek, crossfade), SkinData CPU skinning, GltfAnimationLoader, and ProceduralAnimation helpers in C++ and CTest.',
        whyItMatters: 'Provides a clean foundation for animated characters and rigs; not yet wired into the core Editor UI or main Renderer draw path.',
      },
      {
        name: 'Procedural World Generation Library',
        status: 'partial',
        summary: 'Modular src/WorldGen/ subsystem (11 headers) supporting deterministic chunk streaming, biome/noise sampling, road networks, and MapRegistry (.hmap) configurations.',
        whyItMatters: 'Powers large driving/open-world custom runners and tests outside the default Horizon Studio editor tabs.',
      },
      {
        name: 'Vehicle Animation, Lighting & VFX Libraries',
        status: 'partial',
        summary: 'Reusable C++ modules (include/horizon/Vehicle/, VFX/, UI/) for articulated vehicle rigs, lighting controllers, smoke/skid VFX, and telemetry HUDs tested via CTest.',
        whyItMatters: 'Keeps specialized simulation systems cleanly decoupled from the minimal core engine editor.',
      },
    ],
  },
  {
    id: 'scripting',
    title: 'C# Scripting & C-ABI v4',
    description: 'Native C++20 engine speed paired with safe, hot-reloadable managed C# gameplay.',
    items: [
      {
        name: 'Dynamic CoreCLR Host (hostfxr)',
        status: 'implemented',
        summary: 'Hosts .NET 8+ (compatible with .NET 9/10 rollForward) dynamically via hostfxr over versioned C-ABI v4 (kScriptingAbiVersion = 4).',
        whyItMatters: 'Exposes transforms, input, mouse/axes, camera, material, raycast, audio, scene queries, and vehicle telemetry safely via uint64_t entity IDs.',
      },
      {
        name: 'Validate-Before-Unload Hot-Reload',
        status: 'implemented',
        summary: 'Loads candidate DLLs from MemoryStream inside a collectible AssemblyLoadContext before tearing down the active ALC, preserving serialized fields.',
        whyItMatters: 'A broken script edit never crashes the editor or wipes your currently running gameplay session.',
      },
      {
        name: 'Built-In C# Breakpoint Debugger',
        status: 'planned',
        summary: 'No integrated debugger inside Horizon Studio yet. Portable PDBs (/debug:portable) and generated .csproj files allow attaching external IDEs.',
        whyItMatters: 'Keep your preferred C# workflow in VS Code, Visual Studio, or Rider while iterating quickly.',
      },
    ],
  },
  {
    id: 'editor',
    title: 'Horizon Studio Editor & Assets',
    description: 'Responsive Dear ImGui v1.91.9b desktop workspace with Graphite & Antique Brass branding.',
    items: [
      {
        name: 'Persistent Split-Pane IDE & Gizmos',
        status: 'implemented',
        summary: 'Resizable 5 px splitters persisted to editor_layout.ini (HORIZON_LAYOUT 1), tree Hierarchy with drag-and-drop parenting, mixed-value multi-select Inspector, Möller–Trumbore ray picking, and Move/Rotate/Scale gizmos with snapping.',
        whyItMatters: 'Delivers fast, predictable 3D scene authoring without heavy multi-gigabyte editor frameworks.',
      },
      {
        name: 'Transactional Projects, Registry v2 & Export',
        status: 'implemented',
        summary: 'HORIZON_PROJECT 1 atomic saves, ProjectManager::openProjectTransactional() rollback, HORIZON_ASSET_REGISTRY 2 FNV-1a GUIDs, .obj/.gltf/.glb import, and profile-aware staged Windows exports.',
        whyItMatters: 'Protects user work from corrupted startup scenes, broken relative paths, or partial failed exports.',
      },
      {
        name: 'ImGui Docking & 2D HUD Layout Editor',
        status: 'planned',
        summary: 'Uses the non-docking Dear ImGui v1.91.9b master branch; a visual drag-and-drop 2D Canvas/HUD editor is not yet implemented.',
        whyItMatters: 'Keeps the UI dependency compact while persistent split panes maintain repeatable layouts.',
      },
    ],
  },
];
