export const SITE = {
  name: 'Horizon Engine',
  editorName: 'Horizon Studio',
  version: '0.39.2',
  versionTag: 'v0.39.2',
  license: 'MIT',
  platform: 'Windows 10/11 (x64)',
  graphicsApi: 'OpenGL 3.3 Core',
  coreLang: 'C++20',
  scriptingLang: 'C# (.NET 8+ CoreCLR, C-ABI v4)',
  sceneFormat: 'HORIZON_SCENE 2 (v1 compatible)',
  projectFormat: 'HORIZON_PROJECT 1',
  registryFormat: 'HORIZON_ASSET_REGISTRY 2 (v1 compatible)',
  repoUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development',
  releasesUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/releases',
  dotnetUrl: 'https://dotnet.microsoft.com/en-us/download/dotnet/8.0',
  innoUrl: 'https://www.innosetup.com',
  installerFile: './downloads/HorizonEngine-0.39.2-Setup.exe',
  installerName: 'HorizonEngine-0.39.2-Setup.exe',
  installerSize: '3.38 MB (3,545,345 bytes)',
  installerSha256: 'FC2B8BE184C4707F116BA697C0686B35036CFA28F76A93DA7CBE811A386164BD',
  handbookFile: './downloads/HorizonEngine-Official-Documentation-v0.39.2.pdf',
  handbookName: 'HorizonEngine-Official-Documentation-v0.39.2.pdf',
  handbookSize: '0.32 MB (58 pages)',
  handbookSha256: 'C4FDC7DA6116E4A8DCDF82D415FD9D0429EB2E0D6E4A0B1BC721F2778E97C759',
  logo: './assets/horizon-logo.png',
  testSummary: 'FMOD-free public MIT build + optional Jolt v5.7.0 (Release & Debug verified)',
} as const;

export type PageRoute =
  | 'home'
  | 'features'
  | 'download'
  | 'docs'
  | 'showcase'
  | 'roadmap'
  | 'about';

export const NAV_ITEMS: { id: PageRoute; label: string }[] = [
  { id: 'home', label: 'Home' },
  { id: 'features', label: 'Features' },
  { id: 'download', label: 'Download' },
  { id: 'docs', label: 'Documentation' },
  { id: 'showcase', label: 'Showcase' },
  { id: 'roadmap', label: 'Roadmap' },
  { id: 'about', label: 'About' },
];

export interface ArchiveRelease {
  version: string;
  tag: string;
  title: string;
  notes: string;
  installer?: {
    name: string;
    href: string;
    size: string;
    sha256: string;
  };
  handbook?: {
    name: string;
    href: string;
    size: string;
    sha256: string;
  };
  archiveNote?: string;
}

export const PREVIOUS_RELEASES: ArchiveRelease[] = [
  {
    version: '0.37.1',
    tag: 'v0.37.1',
    title: 'Critical Reliability Hotfix',
    notes: 'Transactional project open rollback, safe AssetRegistry persistence replacement, and startup-scene failure handling.',
    installer: {
      name: 'HorizonEngine-0.37.1-Setup.exe',
      href: './downloads/HorizonEngine-0.37.1-Setup.exe',
      size: '2.65 MB (2,775,303 bytes)',
      sha256: 'B9A5A02EF67A66044C0A03956B310978E1A07682E2AA976031BA1B8BC13374E0',
    },
    handbook: {
      name: 'HorizonEngine-Official-Documentation-v0.37.1.pdf',
      href: './downloads/HorizonEngine-Official-Documentation-v0.37.1.pdf',
      size: '0.32 MB (58 pages)',
      sha256: '17020E0A729AD68F9E2D74BE21D082048FD235CB9ABB634B45372ED568489476',
    },
  },
  {
    version: '0.37.0',
    tag: 'v0.37.0',
    title: 'Stability, Reliability & Release Quality',
    notes:
      'Atomic .hproj and editor_layout.ini writes, project name/path validation, clean state reset on project switch, synced MaterialUndoPatch undo/redo, duplicate GUID/path rejection in AssetRegistry, Profiler Min 0.00 ms fix, automated --run-benchmarks 5-scenario exports, and StabilityV37Test (18/18 suites).',
    installer: {
      name: 'HorizonEngine-0.37.0-Setup.exe',
      href: './downloads/HorizonEngine-0.37.0-Setup.exe',
      size: '2.64 MB (2,772,799 bytes)',
      sha256: '9FCF46CCE81F9297384660C24FCD1E747D006EDEF22403E7F1414C00F531E56F',
    },
    handbook: {
      name: 'HorizonEngine-Official-Documentation-v0.37.0.pdf',
      href: './downloads/HorizonEngine-Official-Documentation-v0.37.0.pdf',
      size: '0.32 MB (58 pages)',
      sha256: '1F880031841BB04055CA6980F6F810A855702A5D58FE0809C936E0AF4DDEC32C',
    },
  },
  {
    version: '0.36.0',
    tag: 'v0.36.0',
    title: 'Advanced Profiler & Performance Monitoring',
    notes:
      'Async OpenGL 3.3 Core GL_TIME_ELAPSED query ring (GpuTimerRing), 2×2 real-time Profiler graphs (FPS, CPU ms, GPU ms, Win32 Working Set MB), GL state/texture binding cache, 5 reproducible Benchmark scenarios with CSV/JSON export, 5 persisted performance presets (Very Low–Custom with render scale), and ProfilerAdvancedTest (17/17 suites).',
    installer: {
      name: 'HorizonEngine-0.36.0-Setup.exe',
      href: './downloads/HorizonEngine-0.36.0-Setup.exe',
      size: '2.64 MB (2,763,689 bytes)',
      sha256: '9FD5A7AECC7603D401EED01547CB18173CA1E73E34CECA4E773C909F0F131831',
    },
    handbook: {
      name: 'HorizonEngine-Official-Documentation-v0.36.0.pdf',
      href: './downloads/HorizonEngine-Official-Documentation-v0.36.0.pdf',
      size: '0.32 MB (58 pages)',
      sha256: '292C1C1B11F0C09AC97FBD1A8AE51A681688F2F2C0697A503E032252D62E7387',
    },
  },
  {
    version: '0.35.0',
    tag: 'v0.35.0',
    title: 'Professional Material Editor',
    notes:
      'Reusable .hmat material asset format (HORIZON_MATERIAL 1), dedicated Materials tab with live isolated OpenGL 3.3 Core FBO preview (Sphere/Cube/Plane), live texture thumbnails with missing-file warnings, shared live propagation, GLB sub-mesh isolation, MAT_REF scene serialization with inline fallback, undo/redo transactions, and MaterialAssetTest (16/16 suites).',
  },
  {
    version: '0.34.2',
    tag: 'v0.34.2',
    title: 'Embedded GLB Texture Pipeline Fix',
    notes:
      'Embedded GLB bufferView and base64 data: URI texture decoding (PNG/JPEG/BMP/TGA/PPM), MIME & magic-byte sniffing, split metallicRoughnessTexture channels, #node:<idx> sub-mesh caching, portable assets/imported/ extraction, and one-shot missing-texture warnings.',
    installer: {
      name: 'HorizonEngine-0.34.2-Setup.exe',
      href: './downloads/HorizonEngine-0.34.2-Setup.exe',
      size: '2.60 MB (2,727,386 bytes)',
      sha256: 'C3EF03AC9D6EDED9A9E83BBD4DBC8057C220EE4004E93FCE63B38DC11984F471',
    },
  },
  {
    version: '0.34.0',
    tag: 'v0.34.0',
    title: 'Complete Asset Pipeline',
    notes:
      'PNG/JPEG via stb_image.h, glTF 2.0 & GLB via cgltf.h, 3-pane Asset Browser with OpenGL thumbnails and interactive 3D wireframe preview, Asset Registry v2, viewport drag-and-drop, and AssetPipelineTest (15/15 suites).',
    installer: {
      name: 'HorizonEngine-0.34.0-Setup.exe',
      href: './downloads/HorizonEngine-0.34.0-Setup.exe',
      size: '2.58 MB (2,703,607 bytes)',
      sha256: '5543FD1F3909EEEE78FF44A221652792734D5B8F0BF19C2C9D30F795C4BF3E6E',
    },
    handbook: {
      name: 'HorizonEngine-Official-Documentation-v0.34.0.pdf',
      href: './downloads/HorizonEngine-Official-Documentation-v0.34.0.pdf',
      size: '0.32 MB (58 pages)',
      sha256: '122A5A6F1D8107CA4B15BAE9516BE0A293522F5B294265C0191A3B7FAE43D93D',
    },
  },
  {
    version: '0.33.0',
    tag: 'v0.33.0',
    title: 'Editor Refinement',
    notes:
      'Resizable 5 px splitters with versioned editor_layout.ini (HORIZON_LAYOUT 1), recursive tree Hierarchy with drag-and-drop parenting & cycle prevention, inline F2 rename, Shift+Click range select, multi-object mixed-value Inspector, guarded Q/W/E/R/F2/Ctrl+F/Ctrl+1/2/3 shortcuts, and EditorRefinementTest (15/15 suites).',
    installer: {
      name: 'HorizonEngine-0.33.0-Setup.exe',
      href: './downloads/HorizonEngine-0.33.0-Setup.exe',
      size: '2.50 MB (2,625,198 bytes)',
      sha256: '13E6B2DCBE33CE7B5FDA11959E1BEFB1FA9DA55A6657E22BDB3308A2134D2772',
    },
    handbook: {
      name: 'HorizonEngine-Official-Documentation-v0.33.0.pdf',
      href: './downloads/HorizonEngine-Official-Documentation-v0.33.0.pdf',
      size: '0.32 MB (57 pages)',
      sha256: 'C7EC1EA066EF99475E71B935B305856FB72CD6C39A3B1B283D7612C2D1AF055D',
    },
  },
  {
    version: '0.32.0',
    tag: 'v0.32.0',
    title: 'Complete Viewport Interaction System',
    notes:
      'Pivot-based viewport camera (RMB orbit, MMB pan, wheel zoom, F focus, Home reset), exact Möller–Trumbore ray-based object picking with Ctrl+Click multi-select, interactive Move/Rotate (48-segment rings)/Scale gizmos, Local/Global toggle, SnapCfg, Escape cancel, and ViewportInteractionTest (14/14 suites).',
    installer: {
      name: 'HorizonEngine-0.32.0-Setup.exe',
      href: './downloads/HorizonEngine-0.32.0-Setup.exe',
      size: '2.50 MB (2,617,572 bytes)',
      sha256: '825915473A597E89ED71915CCE17011125855BDD49DAFD1C082F65F8CD2C3A16',
    },
    handbook: {
      name: 'HorizonEngine-Official-Documentation-v0.32.0.pdf',
      href: './downloads/HorizonEngine-Official-Documentation-v0.32.0.pdf',
      size: '0.32 MB (57 pages)',
      sha256: 'E2EDAAC137492D2484A7F5E8F8B2BF9368BA34AA471645CF22BC614C01D47C10',
    },
  },
  {
    version: '0.31.0',
    tag: 'v0.31.0',
    title: 'Stabilisation, Reliability & Engineering Improvement Release',
    notes:
      'Pre-edit EditorHistory transactions, Unsaved Changes modal, PathResolver & AssetRegistry (.hreg GUIDs), validate-before-unload C# hot-reload, spatial-hash physics broadphase, decoder hardening, atomic staged exports, Windows installer, and 56-page handbook.',
    installer: {
      name: 'HorizonEngine-0.31.0-Setup.exe',
      href: './downloads/HorizonEngine-0.31.0-Setup.exe',
      size: '2.48 MB (2,601,000 bytes)',
      sha256: 'F88CC7335E9F900AEC60F66154B65705E94DD2A53DC60EC0E2C1544DD6C23FF8',
    },
    handbook: {
      name: 'HorizonEngine-Official-Documentation-v0.31.0.pdf',
      href: './downloads/HorizonEngine-Official-Documentation-v0.31.0.pdf',
      size: '0.31 MB (56 pages)',
      sha256: '670F0092B340DC85392849407E23C28CCCAB20412541BE55E13D386F71B6B638',
    },
  },
  {
    version: '0.30.0',
    tag: 'v0.30.0',
    title: 'Game Development Platform & Modernization',
    notes:
      'Introduced ProjectManager (.hproj templates), BuildPipeline standalone export, CLI flags (--game, --scene, --version), SkyCollectorCS reference game, and standardized build/dist layout.',
    archiveNote:
      'No standalone Windows Setup installer or PDF handbook was published for v0.30.0 (preserved locally as a portable snapshot under dist/HorizonEngine-v0.30.0/).',
  },
];

export const FAQ_ITEMS = [
  {
    q: 'Is Horizon Engine completely free and open source?',
    a: 'Yes. Horizon Engine is released under the permissive MIT License. There are no paid tiers, seat fees, subscriptions, or royalties for personal or commercial projects.',
  },
  {
    q: 'Do I need the full .NET SDK to run Horizon Studio or play exported games?',
    a: 'No. Running Horizon Studio and playing exported games only requires the .NET 8.0 (x64) Runtime (or newer major version such as .NET 9 or .NET 10) with hostfxr.dll. A C# compiler (Visual Studio Build Tools Roslyn csc.exe or the .NET SDK) is only required if you compile new C# scripts.',
  },
  {
    q: 'Will Horizon Engine run on low-end laptops and integrated Intel GPUs?',
    a: 'Yes. OpenGL 3.3 Core is chosen specifically for broad compatibility with older and integrated graphics hardware. The Low quality preset disables shadows, PBR shading, skybox, and Soft Glow for maximum responsiveness.',
  },
  {
    q: 'Which asset formats are currently supported?',
    a: 'Verified supported formats in v0.37.1 are .obj, .gltf, and .glb 3D models; .png, .jpg/.jpeg, .bmp, .tga, and .ppm textures; .hmat PBR material assets; and uncompressed PCM .wav audio. FBX, skeletal glTF animations, MP3, and OGG decoders are not yet implemented.',
  },
  {
    q: 'Are v0.31–v0.37.0 projects compatible with v0.37.1?',
    a: 'Yes. HORIZON_PROJECT 1, HORIZON_SCENE 1/2, and HORIZON_ASSET_REGISTRY 1/2 files remain compatible. Opening an older project automatically scans assets/, updates asset_registry.hreg, and migrates in-project absolute paths to portable relative paths.',
  },
  {
    q: 'Does the installer delete my projects when upgrading or uninstalling?',
    a: 'No. Keep your projects outside C:\\Program Files\\Horizon Engine (for example, Documents\\Horizon Projects). Upgrades, repairs, and uninstalls never delete user-created projects.',
  },
];

export const SHOWCASE_EXAMPLES = [
  {
    id: 'sky-collector-cs',
    name: 'SkyCollectorCS',
    badge: 'Official C# Example Game',
    summary:
      'A complete playable 3D collectible reference project demonstrating .hproj configuration, PBR-lit arena geometry, trigger physics, built-in audio cues, and hot-reloadable C# scripts executed inside the real .NET 8+ CoreCLR host.',
    path: 'examples/SkyCollectorCS/',
    repoPath: `${SITE.repoUrl}/tree/main/examples/SkyCollectorCS`,
    files: [
      'SkyCollectorCS.hproj',
      'sky_collector_cs.hscene',
      'GameManager.cs',
      'PlayerController.cs',
      'CoinSpinner.cs',
      'HazardPatrol.cs',
    ],
    tech: ['C# CoreCLR', 'Horizon.Core.dll', 'HORIZON_SCENE 2', 'Trigger Physics', 'AudioEngine'],
    controls: 'WASD / Arrows move · Space jump · Collect all coins · Avoid patrolling hazards',
    accent: '#C59B4E',
  },
  {
    id: 'first-playable',
    name: 'FirstPlayable — Horizon Sky Collector',
    badge: 'Official Native Demo Scene',
    summary:
      'The original native C++20 demo arena introduced in v0.20.0. Built entirely with Horizon’s native World, AssetManager, Mesh, Material, Light, PhysicsWorld, AudioEngine, Camera, and Editor systems—playable directly via F5 inside Horizon Studio.',
    path: 'examples/FirstPlayable/',
    repoPath: `${SITE.repoUrl}/tree/main/examples/FirstPlayable`,
    files: ['sky_collector.hscene', 'README.md'],
    tech: ['C++20 Native', 'OpenGL 3.3', 'PlayableGame', '8 Coins', '2 Hazards'],
    controls: 'WASD / Arrows move · Space jump · P pause · R restart · F5 / ESC return to editor',
    accent: '#9A978F',
  },
];
