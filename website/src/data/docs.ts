export interface DocBlock {
  type: 'p' | 'h3' | 'ul' | 'ol' | 'code' | 'callout' | 'table';
  text?: string;
  items?: string[];
  lang?: string;
  label?: string;
  code?: string;
  variant?: 'info' | 'warn';
  headers?: string[];
  rows?: string[][];
}

export interface DocSection {
  id: string;
  title: string;
  summary: string;
  sourceRef: string;
  keywords: string[];
  blocks: DocBlock[];
}

export const DOC_SECTIONS: DocSection[] = [
  {
    id: 'getting-started',
    title: 'Getting Started',
    summary: 'Overview of Horizon Engine v0.39.2, formats, runtime backends, and verified CLI flags.',
    sourceRef: 'README.md · include/horizon/Core/Version.hpp',
    keywords: ['start', 'overview', 'quickstart', 'launch', 'version', '0.39.2', 'cli', 'jolt'],
    blocks: [
      {
        type: 'p',
        text: 'Horizon Engine v0.39.2 (Horizon Interactive) is a free, open-source MIT-licensed 3D game engine written in C++20 with OpenGL 3.3 Core rendering, GLFW 3.4, Dear ImGui v1.91.9b, Jolt Physics v5.7.0 (ON by default), and .NET 8+ CoreCLR C# scripting over C-ABI v4.',
      },
      {
        type: 'h3',
        text: 'Core Formats & Contracts',
      },
      {
        type: 'ul',
        items: [
          'Project format: HORIZON_PROJECT 1 (.hproj, atomic writes + transactional open rollback)',
          'Scene format: HORIZON_SCENE 2 (backward-compatible with v1)',
          'Material format: HORIZON_MATERIAL 1 (.hmat reusable PBR materials)',
          'Asset registry: HORIZON_ASSET_REGISTRY 2 (v1 compatible, asset_registry.hreg)',
          'Scripting contract: kScriptingAbiVersion = 4 (uint64_t entity IDs, camera/input/vehicle APIs)',
          'Vehicle config: HORIZON_VEHICLE 1 (.hveh)',
        ],
      },
      {
        type: 'code',
        lang: 'powershell',
        label: 'Verified Horizon.exe CLI commands',
        code: 'Horizon.exe\nHorizon.exe --version\nHorizon.exe --physics jolt\nHorizon.exe --project "examples\\SkyCollectorCS\\SkyCollectorCS.hproj"\nHorizon.exe --game "examples\\SkyCollectorCS\\SkyCollectorCS.hproj"\nHorizon.exe --scene "examples\\FirstPlayable\\sky_collector.hscene"\nHorizon.exe --run-benchmarks "out\\benchmarks\\v0.39.2"',
      },
    ],
  },
  {
    id: 'building',
    title: 'Building from Source',
    summary: 'Verified Windows CMake configuration, FetchContent dependencies, and build flags.',
    sourceRef: 'BUILDING.md · CMakeLists.txt',
    keywords: ['build', 'cmake', 'ninja', 'nmake', 'msvc', 'fmod', 'jolt', 'compile', 'ctest'],
    blocks: [
      {
        type: 'p',
        text: 'Open an x64 Native Tools Command Prompt for Visual Studio (or initialize vcvars64.bat) and configure CMake 3.20+ with Ninja or NMake Makefiles.',
      },
      {
        type: 'table',
        headers: ['CMake Option', 'Default', 'Description'],
        rows: [
          ['HORIZON_ENABLE_JOLT', 'ON', 'Builds HorizonJolt with pinned Jolt Physics v5.7.0 (MIT License).'],
          ['HORIZON_ENABLE_FMOD', 'OFF', 'Optional FmodAudioBackend adapter requiring a user-supplied FMOD Studio API SDK.'],
          ['HORIZON_FMOD_SDK_ROOT', '""', 'Path to local FMOD Studio API Windows SDK (never bundled).'],
        ],
      },
      {
        type: 'code',
        lang: 'powershell',
        label: 'Clone, configure, build, and run CTest',
        code: 'git clone https://github.com/AdityaBisht-Coder/Horizon-development.git\ncd Horizon-development\n\ncmake -S . -B build/release_nofmod -G "NMake Makefiles" `\n  -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF -DHORIZON_ENABLE_JOLT=ON\ncmake --build build/release_nofmod --target Horizon\n\n# Launch Horizon Studio\n.\\build\\release_nofmod\\Horizon.exe',
      },
      {
        type: 'callout',
        variant: 'info',
        text: 'CMake fetches GLFW 3.4, Dear ImGui v1.91.9b, and Jolt Physics v5.7.0 automatically. Vendored headers in external/ (glad, stb_image, stb_image_write, cgltf) need no download.',
      },
    ],
  },
  {
    id: 'installation',
    title: 'Installation',
    summary: 'Official Windows x64 installer, checksum verification, and .NET runtime requirements.',
    sourceRef: 'docs/getting-started/installation.md',
    keywords: ['install', 'setup', 'windows', 'dotnet', 'runtime', 'checksum', 'sha256'],
    blocks: [
      {
        type: 'p',
        text: 'Download HorizonEngine-0.39.2-Setup.exe from the v0.39.2 GitHub Release on Windows 10/11 (x64). Verify the SHA-256 hash against checksums-v0.39.2.txt before running.',
      },
      {
        type: 'code',
        lang: 'powershell',
        label: 'Verify SHA-256 checksum & .NET runtime',
        code: 'Get-FileHash .\\HorizonEngine-0.39.2-Setup.exe -Algorithm SHA256\ndotnet --list-runtimes',
      },
      {
        type: 'callout',
        variant: 'warn',
        text: 'The public installer is currently unsigned (no Authenticode certificate), so Windows SmartScreen may display an unknown publisher prompt. The public installer is FMOD-free and contains zero Horizon Drive game assets.',
      },
    ],
  },
  {
    id: 'editor',
    title: 'Horizon Studio Editor',
    summary: 'Workspace layout, viewport interaction, gizmos, Material Editor, and undo/redo.',
    sourceRef: 'docs/manual/editor-layout.md · viewport-and-gizmos.md',
    keywords: ['editor', 'studio', 'hierarchy', 'inspector', 'gizmo', 'shortcut', 'material', 'hmat', 'profiler'],
    blocks: [
      {
        type: 'p',
        text: 'Horizon Studio uses persistent resizable split panes (editor_layout.ini, HORIZON_LAYOUT 1) built on Dear ImGui v1.91.9b with Graphite, Charcoal, Antique Brass, and Warm Silver styling.',
      },
      {
        type: 'table',
        headers: ['Shortcut / Control', 'Scope', 'Action'],
        rows: [
          ['RMB drag / MMB drag / Wheel', 'Viewport', 'Orbit camera / Pan / Smooth exponential zoom'],
          ['F / Home', 'Viewport', 'Focus selected entity / Reset scene view'],
          ['Click / Ctrl+Click', 'Viewport', 'Möller–Trumbore ray pick / Toggle multi-select'],
          ['Q / W / E / R', 'Editor', 'Select / Move / Rotate / Scale tools'],
          ['Escape', 'Viewport', 'Cancel active gizmo drag and restore transform'],
          ['Ctrl+S / Ctrl+Z / Ctrl+Y', 'Editor', 'Save scene / Undo / Redo (includes MaterialUndoPatch)'],
          ['F5', 'Editor', 'Enter or Exit Play Mode (restores pre-play world)'],
        ],
      },
      {
        type: 'ul',
        items: [
          'Bottom tabs: Assets, Console, Profiler, C# Scripting, Build & Export, Graphics & Lighting, Materials.',
          'Transactional project open prevents false-positive loads or demo fallbacks on missing/corrupt startup scenes.',
          'Shortcuts are safely guarded against ImGui text-input focus.',
        ],
      },
    ],
  },
  {
    id: 'architecture',
    title: 'Architecture & Subsystems',
    summary: 'Subsystem ownership, rendering pipeline, dual physics backends, and audio stack.',
    sourceRef: 'docs/architecture/overview.md',
    keywords: ['architecture', 'engine', 'renderer', 'physics', 'jolt', 'audio', 'fmod', 'worldgen', 'animation'],
    blocks: [
      {
        type: 'p',
        text: 'Engine (include/horizon/Engine.hpp) owns all core subsystems explicitly by value and progresses deterministically through EngineInitStage from Uninitialized to FullyInitialized.',
      },
      {
        type: 'table',
        headers: ['Subsystem', 'Key Modules', 'Status (v0.39.2)'],
        rows: [
          ['Renderer', 'OpenGL 3.3 Core PBR, shadows, fog, HDR skybox, instancing, culling, LOD, GpuTimerRing', 'Implemented'],
          ['Scene & Assets', 'World, GameObject, HORIZON_SCENE 2, .hmat, cgltf, stb_image, AssetRegistry v2', 'Implemented'],
          ['Physics', 'Built-in spatial-hash (default) + Jolt Physics v5.7.0 (--physics jolt)', 'Implemented'],
          ['Audio', '32-voice 44.1 kHz WaveOut 3D mixer + WMF decoding (optional FMOD adapter OFF)', 'Implemented'],
          ['Scripting', 'CoreCLR hostfxr, Horizon.Runtime.dll, Horizon.Core.dll, C-ABI v4', 'Implemented'],
          ['Animation', 'AnimationSystem, GltfAnimationLoader, SkinData CPU skinning', 'C++ library (not yet in Editor UI)'],
          ['WorldGen / Vehicle', 'Deterministic chunk streaming, MapRegistry (.hmap), 120 Hz VehiclePhysics', 'C++ library / runtime runners'],
        ],
      },
    ],
  },
  {
    id: 'scripting-sdk',
    title: 'C# Scripting SDK (C-ABI v4)',
    summary: 'CoreCLR hosting, Horizon.Core APIs, collectible ALC hot-reload, and compiler discovery.',
    sourceRef: 'docs/architecture/scripting-abi-v4.md · managed/Horizon.Core/',
    keywords: ['csharp', 'c#', 'scripting', 'coreclr', 'hostfxr', 'abi', 'v4', 'hot-reload', 'serializefield'],
    blocks: [
      {
        type: 'code',
        lang: 'csharp',
        label: 'examples/SkyCollectorCS/CoinSpinner.cs',
        code: 'using Horizon.Core;\n\nnamespace SkyCollectorCS\n{\n    public class CoinSpinner : GameBehaviour\n    {\n        [SerializeField] public float SpinSpeed = 115.0f;\n\n        public override void Update(float deltaTime)\n        {\n            Transform.Rotate(new Vec3(0f, SpinSpeed * deltaTime, 0f));\n        }\n    }\n}',
      },
      {
        type: 'table',
        headers: ['Horizon.Core API', 'Key Members'],
        rows: [
          ['GameBehaviour', 'Awake, Start, Update, FixedUpdate, OnCollisionEnter, OnTriggerEnter, OnDestroy'],
          ['Entity & Transform', 'Id, Name, Tag, Parent, FindChildByName, WorldPosition, Rotate, Translate, GetComponent<T>'],
          ['Camera & Input', 'Position, Rotation, FieldOfView, LookAt, FollowTarget, GetKey, Mouse & Axis input'],
          ['Physics & Vehicle', 'Physics.Raycast(...), Vehicle create/inputs/gear/telemetry via C-ABI v4'],
          ['Audio & Scene', 'Audio.Play(clip, vol, AudioChannel), Scene.FindByName / FindByTag / FindAllByTag'],
        ],
      },
    ],
  },
  {
    id: 'troubleshooting',
    title: 'Troubleshooting & Limitations',
    summary: 'Honest list of current engine limits and common setup fixes.',
    sourceRef: 'docs/troubleshooting.md',
    keywords: ['troubleshoot', 'limits', 'fbx', 'ogg', 'exr', 'bloom', 'animation', 'smartscreen'],
    blocks: [
      {
        type: 'table',
        headers: ['Symptom / Limit', 'Details & Guidance'],
        rows: [
          ['Missing .NET runtime', 'Install x64 .NET 8.0+ Runtime (Microsoft.NETCore.App + hostfxr.dll).'],
          ['Unsigned Windows installer', 'Verify SHA-256 against checksums-v0.39.2.txt or build from source.'],
          ['Unsupported formats', 'No .fbx, .exr, or .ogg decoders yet. Use .glb/.gltf/.obj, .hdr/.png/.jpg, and .wav/.mp3/.flac.'],
          ['Soft Glow & Shadows', 'Single-pass bright lift and single texel-snapped PCF shadow map (no multi-pass HDR bloom/CSM in core Renderer yet).'],
          ['AnimationSystem wiring', 'Keyframe playback and CPU skinning exist in C++ and CTest, not yet wired into core Editor/Renderer UI.'],
        ],
      },
    ],
  },
];
