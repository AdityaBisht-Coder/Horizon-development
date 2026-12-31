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
    summary: 'Overview of Horizon Engine v0.39.2, design principles, and quick-launch commands.',
    sourceRef: 'README.md',
    keywords: ['start', 'overview', 'quickstart', 'launch', 'version', '0.39.2'],
    blocks: [
      {
        type: 'p',
        text: 'Horizon Engine v0.39.2 is a lightweight, open-source (MIT) 3D game engine built with C++20, OpenGL 3.3 Core, GLFW 3.4, Dear ImGui 1.91.9b, and dynamic .NET 8+ CoreCLR C# scripting (C-ABI v4).',
      },
      {
        type: 'h3',
        text: 'Key Formats & Standards',
      },
      {
        type: 'ul',
        items: [
          'Project format: HORIZON_PROJECT 1 (.hproj, atomic saves)',
          'Scene format: HORIZON_SCENE 2 (backwards compatible with v1)',
          'Material format: HORIZON_MATERIAL 1 (.hmat reusable PBR assets)',
          'Asset registry: HORIZON_ASSET_REGISTRY 2 (v1 compatible, asset_registry.hreg)',
          'Prefabs: .hprefab reusable entity blueprints',
          'Scripting ABI: kScriptingAbiVersion = 2 (uint64_t entity IDs)',
        ],
      },
      {
        type: 'code',
        lang: 'powershell',
        label: 'Verified Horizon.exe CLI commands',
        code: 'Horizon.exe\nHorizon.exe --version\nHorizon.exe --project "examples\\SkyCollectorCS\\SkyCollectorCS.hproj"\nHorizon.exe --game "examples\\SkyCollectorCS\\SkyCollectorCS.hproj"\nHorizon.exe --scene "examples\\FirstPlayable\\sky_collector.hscene"\nHorizon.exe --run-benchmarks "out\\benchmarks\\v0.37.0"',
      },
      {
        type: 'callout',
        variant: 'info',
        text: 'Horizon.exe accepts --project to open a project directly in Horizon Studio, --game to launch in standalone game mode, --scene for standalone scenes, and --run-benchmarks <dir> for automated 5-scenario GPU benchmarking.',
      },
    ],
  },
  {
    id: 'installation',
    title: 'Installation',
    summary: 'Windows Setup Wizard, system requirements, .NET runtime detection, and uninstallation.',
    sourceRef: 'docs/INSTALLATION.md',
    keywords: ['install', 'setup', 'windows', 'dotnet', 'runtime', 'inno', 'uninstall', 'upgrade'],
    blocks: [
      {
        type: 'p',
        text: 'Run dist/HorizonEngine-0.39.2-Setup.exe (Inno Setup 6.7.3) on Windows 10/11 (x64). An OpenGL 3.3 Core GPU and the .NET 8.0+ (x64) Runtime (Microsoft.NETCore.App + hostfxr.dll) are required.',
      },
      {
        type: 'table',
        headers: ['Component', 'Type', 'Contents'],
        rows: [
          ['Horizon Studio & Core Runtime', 'Required', 'Horizon.exe, RunEditor.bat, LICENSE, managed/Horizon.Core.dll, Horizon.Runtime.dll, Horizon.runtimeconfig.json'],
          ['Example Projects', 'Optional', 'examples/SkyCollectorCS/, scripts/SkyCollectorCS.Scripts.dll, RunSkyCollectorCS.bat'],
          ['Documentation', 'Optional', 'README.md, CHANGELOG.md, BUILDING.md, docs/*.md'],
        ],
      },
      {
        type: 'h3',
        text: 'Verify .NET Runtime',
      },
      {
        type: 'code',
        lang: 'powershell',
        label: 'Check compatible .NET runtimes',
        code: 'dotnet --list-runtimes\n# Look for Microsoft.NETCore.App 8.x.x (or 9.x.x / 10.x.x)',
      },
      {
        type: 'h3',
        text: 'Build the Installer from Source',
      },
      {
        type: 'code',
        lang: 'powershell',
        label: 'tools/build_installer.ps1',
        code: 'powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1 -OverwriteExisting',
      },
      {
        type: 'callout',
        variant: 'info',
        text: 'The full .NET SDK is NOT required just to run Horizon Studio or play exported games. Setup detects incompatible missing runtimes, offers the official Microsoft download page, and exits cleanly without modifying your system.',
      },
    ],
  },
  {
    id: 'first-project',
    title: 'Creating Your First Project',
    summary: 'Templates, directory layout, saving scenes, and project portability.',
    sourceRef: 'docs/PROJECTS_AND_EXPORT.md',
    keywords: ['project', 'template', 'hproj', 'create', 'folder', 'assets', 'hreg'],
    blocks: [
      {
        type: 'ol',
        items: [
          'Launch Horizon Studio and open File → New Project....',
          'Choose a Name and a Location outside Program Files (e.g., Documents\\Horizon Projects).',
          'Select Empty 3D (PBR) or Sky Collector (C#) template and click Create Project.',
          'Press Ctrl+S to save your scene; asset_registry.hreg tracks your project assets automatically.',
        ],
      },
      {
        type: 'code',
        lang: 'hproj',
        label: 'examples/SkyCollectorCS/SkyCollectorCS.hproj',
        code: 'HORIZON_PROJECT 1\nNAME "SkyCollectorCS"\nVERSION "0.39.2"\nENGINE_VERSION "0.39.2"\nASSET_REGISTRY "asset_registry.hreg"\nSTARTUP_SCENE "sky_collector_cs.hscene"\nASSETS_DIR "assets"\nSCENES_DIR "."\nSCRIPTS_DIR "."\nSCRIPT_ASSEMBLY "scripts/SkyCollectorCS.Scripts.dll"\nWINDOW 1280 720\nQUALITY medium\nEND_PROJECT',
      },
    ],
  },
  {
    id: 'editor',
    title: 'Horizon Studio Editor',
    summary: 'Panels, undo/redo transactions, gizmos, drag-and-drop imports, and shortcuts.',
    sourceRef: 'docs/EDITOR_GUIDE.md',
    keywords: ['editor', 'ui', 'hierarchy', 'inspector', 'gizmo', 'undo', 'redo', 'shortcut', 'drag', 'drop'],
    blocks: [
      {
        type: 'p',
        text: 'Horizon Studio uses a persistent split-pane IDE workspace (editor_layout.ini) styled in Graphite (#16171A), Dark Charcoal (#1F2126), Antique Brass (#C59B4E), and Warm Silver (#C8C4BC).',
      },
      {
        type: 'ul',
        items: [
          'Menu Bar: File, Edit, Create, Play, Build, View, Help → About',
          'Toolbar: New, Save, Undo, Redo, Select/Move/Rotate/Scale, Global/Local, Snap, SnapCfg, Focus, Reset, Scene/Game View, Persp/Ortho, PLAY (F5), Export',
          'Bottom Drawer Tabs: Assets, Console, Profiler, C# Scripting, Build & Export, Graphics & Lighting',
          'Unsaved Changes Modal protects New Scene, Load Scene, Demo, New Project, and Exit',
          'Editor shortcuts respect ImGui::GetIO().WantCaptureKeyboard || WantTextInput',
        ],
      },
      {
        type: 'table',
        headers: ['Input / Shortcut', 'Mode', 'Action'],
        rows: [
          ['RMB + drag / MMB + drag / Wheel', 'Viewport', 'Orbit camera / Pan camera / Smooth exponential zoom'],
          ['F / Home', 'Viewport', 'Focus selected object (scene fallback) / Reset scene view'],
          ['Left-click / Ctrl + Left-click', 'Viewport', 'Select via exact ray picking / Toggle multi-selection'],
          ['Escape', 'Viewport', 'Cancel active transform drag (or exit when idle)'],
          ['Ctrl+S / Ctrl+Z / Ctrl+Y', 'Editor', 'Save / Undo / Redo'],
          ['Ctrl+D / Delete', 'Editor', 'Duplicate / Delete selected object(s)'],
          ['Tab (optional)', 'Editor', 'Legacy free-fly capture (WASD/EQ + mouse)'],
          ['F5', 'Both', 'Enter or Exit Play Mode (restores pre-play world)'],
          ['WASD / Arrows / Space / P / R', 'Play', 'Move, Jump, Pause/Resume, Restart'],
        ],
      },
      {
        type: 'callout',
        variant: 'info',
        text: 'Dear ImGui v1.91.9b (master branch) uses persistent split panes (dockable panels are planned for v0.35.0). Rotate rings (48 segments), Move 4-fin cones, Scale uniform handle, Local/Global, and SnapCfg (0.5 / 15° / 0.1) are all live in v0.32.0.',
      },
    ],
  },
  {
    id: 'projects-export',
    title: 'Projects & Export',
    summary: 'Asset registry, project-relative paths, v0.30 migration, and atomic staged export.',
    sourceRef: 'docs/PROJECTS_AND_EXPORT.md',
    keywords: ['export', 'build', 'pipeline', 'manifest', 'staging', 'relative', 'guid', 'migration'],
    blocks: [
      {
        type: 'p',
        text: 'BuildPipeline::exportStandaloneGame performs profile-aware validation (Development → build/development/Horizon.exe; Release → build/release/Horizon.exe), copies everything into a temporary .staging-* folder, writes export_manifest.txt and quoted RunGame.bat (supporting spaces in paths), and promotes only when zero errors occur.',
      },
      {
        type: 'ul',
        items: [
          'Missing executable, startup scene, or configured SCRIPT_ASSEMBLY DLL causes a hard export error.',
          'asset_registry.hreg preserves stable FNV-1a GUIDs and separates duplicate stems in different folders.',
          'v0.30 projects migrate safely on open without manual reimporting.',
        ],
      },
    ],
  },
  {
    id: 'rendering-physics',
    title: 'Rendering & Physics',
    summary: 'Cook-Torrance PBR, shadow mapping, decoder hardening, broadphase, and exact shape queries.',
    sourceRef: 'docs/RENDERING_AND_PHYSICS.md',
    keywords: ['render', 'pbr', 'shadow', 'bloom', 'glow', 'physics', 'broadphase', 'capsule', 'raycast', 'texture'],
    blocks: [
      {
        type: 'ul',
        items: [
          'PBR shader: Cook-Torrance GGX, screen-space normal mapping, procedural gradient skybox, ACES filmic tone mapping, back-to-front sorted transparency.',
          'Shadows: 1024px (Medium) / 2048px (High) depth FBO with camera-forward texel snapping and 3×3 PCF.',
          'Decoders: Hardened .bmp, .tga (incl. horizontal-origin fix & strict RLE bounds), and .ppm P6 binary (8192 px / 128 MB max).',
          'Physics: Uniform spatial-hash grid broadphase (cell size 4.0), Box (AABB), Sphere, Capsule, 32-bit layers/masks, exact raycast() & overlapSphere(), and PhysicsStats.',
        ],
      },
      {
        type: 'callout',
        variant: 'warn',
        text: 'Known limits: Soft Glow is a single-pass lift (not multi-pass HDR Gaussian bloom). Point lights cap at 8 (droppedPointLights warning). Box colliders are axis-aligned AABBs (no OBB rotation).',
      },
    ],
  },
  {
    id: 'cpp-dev',
    title: 'C++ Development',
    summary: 'Building from source with CMake + MSVC /W4 and running the 14 CTest suites.',
    sourceRef: 'BUILDING.md',
    keywords: ['cpp', 'cmake', 'msvc', 'build', 'compile', 'ctest', 'debug', 'release'],
    blocks: [
      {
        type: 'code',
        lang: 'powershell',
        label: 'Configure, build & test (x64 Native Tools prompt)',
        code: 'cmake -S . -B build/release -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release\ncmake --build build/release\nctest --test-dir build/release --output-on-failure',
      },
      {
        type: 'p',
        text: 'When Roslyn csc.exe or a .NET 8/9/10 shared runtime is unavailable, native targets and the 13 native CTest suites still build and run normally while ScriptingTest is cleanly omitted with an explicit CMake status message.',
      },
    ],
  },
  {
    id: 'scripting-sdk',
    title: 'C# Scripting SDK',
    summary: 'CoreCLR hostfxr integration, C-ABI v4, lifecycle callbacks, hot-reload, and compiler discovery.',
    sourceRef: 'docs/SCRIPTING_SDK.md',
    keywords: ['csharp', 'c#', 'scripting', 'coreclr', 'hostfxr', 'abi', 'hot', 'reload', 'serializefield', 'csc'],
    blocks: [
      {
        type: 'code',
        lang: 'csharp',
        label: 'SpinObject.cs — verified Horizon.Core script',
        code: 'using Horizon.Core;\n\nnamespace GameScripts\n{\n    public class SpinObject : GameBehaviour\n    {\n        [SerializeField] public float SpinSpeed = 90.0f;\n\n        public override void Update(float deltaTime)\n        {\n            Transform.Rotate(new Vec3(0f, SpinSpeed * deltaTime, 0f));\n        }\n    }\n}',
      },
      {
        type: 'h3',
        text: 'Compiler Discovery Priority (v0.31.0)',
      },
      {
        type: 'ol',
        items: [
          'Explicit path set via ScriptCompiler::setConfiguredCompilerPath()',
          'HORIZON_CSC or CSC environment variables',
          'Visual Studio Build Tools / Community / Pro / Enterprise Roslyn csc.exe',
          'Installed .NET SDK Roslyn csc.dll',
        ],
      },
    ],
  },
  {
    id: 'troubleshooting',
    title: 'Troubleshooting',
    summary: 'Verified fixes for setup, OpenGL, keyboard shortcuts, scripting, assets, and exports.',
    sourceRef: 'docs/INSTALLATION.md · Handbook Ch. 28',
    keywords: ['error', 'fix', 'troubleshoot', 'missing', 'dotnet', 'opengl', 'shortcut', 'export', 'fail'],
    blocks: [
      {
        type: 'table',
        headers: ['Symptom', 'Cause', 'Solution'],
        rows: [
          ['Setup reports missing .NET Runtime', 'No x64 Microsoft.NETCore.App ≥ 8 or hostfxr.dll', 'Install x64 .NET 8.0 Runtime (or newer major) from Microsoft.'],
          ['Editor shortcuts unresponsive', 'Focus is inside an ImGui text input', 'Click outside text fields (intentional WantCaptureKeyboard guard).'],
          ['Export fails: missing script DLL', 'Configured SCRIPT_ASSEMBLY not yet compiled', 'Compile *.Scripts.dll before exporting.'],
          ['Textures show stale or missing', 'External edit or path outside project root', 'Keep assets under assets/ and click Assets → Reimport Changed.'],
        ],
      },
    ],
  },
  {
    id: 'api-reference',
    title: 'API Reference',
    summary: 'Quick lookup table for Horizon.Core (C#) and key C++20 engine classes.',
    sourceRef: 'managed/Horizon.Core/EngineApi.cs · include/horizon/',
    keywords: ['api', 'reference', 'entity', 'vec3', 'transform', 'material', 'physics', 'audio', 'scene', 'world'],
    blocks: [
      {
        type: 'table',
        headers: ['C# API (Horizon.Core)', 'Key Members'],
        rows: [
          ['Vec3', 'X, Y, Z, Zero, One, Up, Forward, Right, Length, Normalized, Dot, Cross, Lerp'],
          ['Entity', 'Id, IsValid, Name, Tag, IsVisible, Transform, Material, Physics, GetComponent<T>(), Destroy()'],
          ['GameBehaviour', 'Awake, Start, Update, FixedUpdate, OnCollisionEnter, OnTriggerEnter, OnDestroy'],
          ['Input / Time / Debug', 'GetKey, GetKeyDown, GetKeyUp · DeltaTime, ElapsedTime · Log, LogWarning, LogError'],
          ['Audio / Physics / Scene', 'Audio.Play(clip, vol, AudioChannel) · Physics.Raycast(...) · Scene.FindByName / FindByTag / FindAllByTag'],
        ],
      },
      {
        type: 'table',
        headers: ['C++20 Class', 'Key Methods'],
        rows: [
          ['World', 'createObject, removeObject, isEntityAlive, wasEntityDestroyed, findObjectById, cloneInto'],
          ['EditorHistory', 'pushSnapshot, beginTransaction, commitTransaction, cancelTransaction, undo, redo'],
          ['AssetRegistry / PathResolver', 'resolveInProject, scanDirectory, save, load, findByGuid, findByRelativePath'],
          ['PhysicsWorld', 'fixedUpdate, step, raycast, overlapSphere, setBroadphaseCellSize, getLastStats'],
          ['BuildPipeline', 'resolveBinaryDirForProfile, validateProject, exportStandaloneGame'],
        ],
      },
    ],
  },
];
