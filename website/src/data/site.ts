export const SITE = {
  name: 'Horizon Engine',
  editorName: 'Horizon Studio',
  brand: 'Horizon Interactive',
  motto: 'Going beyond the horizons.',
  version: '0.39.2',
  versionTag: 'v0.39.2',
  license: 'MIT',
  platform: 'Windows 10/11 (x64)',
  graphicsApi: 'OpenGL 3.3 Core',
  coreLang: 'C++20',
  scriptingLang: 'C# (.NET 8+ CoreCLR, C-ABI v4)',
  sceneFormat: 'HORIZON_SCENE 2 (v1 compatible)',
  projectFormat: 'HORIZON_PROJECT 1',
  materialFormat: 'HORIZON_MATERIAL 1 (.hmat)',
  registryFormat: 'HORIZON_ASSET_REGISTRY 2 (v1 compatible)',
  websiteUrl: 'https://horizon-development.pages.dev/',
  repoUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development',
  releasesUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/releases',
  releaseV0392Url: 'https://github.com/AdityaBisht-Coder/Horizon-development/releases/tag/v0.39.2',
  issuesUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/issues',
  contributingUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/CONTRIBUTING.md',
  securityUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/SECURITY.md',
  cocUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/CODE_OF_CONDUCT.md',
  licenseUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/LICENSE',
  noticesUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/THIRD_PARTY_NOTICES.md',
  buildingUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/BUILDING.md',
  changelogUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/CHANGELOG.md',
  docsBlobBase: 'https://github.com/AdityaBisht-Coder/Horizon-development/blob/main/docs',
  dotnetUrl: 'https://dotnet.microsoft.com/en-us/download/dotnet/8.0',
  installerName: 'HorizonEngine-0.39.2-Setup.exe',
  installerUrl:
    'https://github.com/AdityaBisht-Coder/Horizon-development/releases/download/v0.39.2/HorizonEngine-0.39.2-Setup.exe',
  installerSize: '3.38 MB (3,545,345 bytes)',
  installerSha256: 'FC2B8BE184C4707F116BA697C0686B35036CFA28F76A93DA7CBE811A386164BD',
  checksumsName: 'checksums-v0.39.2.txt',
  checksumsUrl:
    'https://github.com/AdityaBisht-Coder/Horizon-development/releases/download/v0.39.2/checksums-v0.39.2.txt',
  handbookName: 'HorizonEngine-Official-Documentation-v0.39.2.pdf',
  handbookFile: './downloads/HorizonEngine-Official-Documentation-v0.39.2.pdf',
  handbookReleaseUrl:
    'https://github.com/AdityaBisht-Coder/Horizon-development/releases/download/v0.39.2/HorizonEngine-Official-Documentation-v0.39.2.pdf',
  handbookSize: '0.32 MB (337,525 bytes · 58 pages)',
  handbookSha256: 'C4FDC7DA6116E4A8DCDF82D415FD9D0429EB2E0D6E4A0B1BC721F2778E97C759',
  logo: './assets/horizon-logo.png',
  testSuiteCount: '39 CTest targets',
  testSummary: 'Public MIT build (FMOD OFF, Jolt v5.7.0 ON by default)',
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
  { id: 'home', label: 'Overview' },
  { id: 'features', label: 'Features' },
  { id: 'docs', label: 'Docs' },
  { id: 'showcase', label: 'Showcase' },
  { id: 'roadmap', label: 'Roadmap' },
  { id: 'about', label: 'About' },
];

export interface VerifiedScreenshot {
  id: string;
  src: string;
  repoSource: string;
  title: string;
  shortLabel: string;
  version: string;
  caption: string;
  alt: string;
}

/**
 * All images are genuine Horizon Studio captures tracked inside this repository.
 * Note: the v0.34.1 welcome-screen capture is intentionally omitted because it shows a local directory path.
 */
export const VERIFIED_SCREENSHOTS: VerifiedScreenshot[] = [
  {
    id: 'editor-scene',
    src: './screenshots/editor_v034_populated.png',
    repoSource: 'documentation/assets/editor_v034_populated.png',
    title: 'Horizon Studio — Populated Scene & Asset Browser',
    shortLabel: 'Editor Workspace',
    version: 'v0.34.0 capture',
    caption:
      'Split-pane desktop editor with Hierarchy tree, OpenGL 3.3 Core Scene Viewport, Inspector, and thumbnail Asset Browser.',
    alt: 'Horizon Studio displaying a populated 3D scene with a brass checker cube, steel grid floor, imported obelisk mesh, Hierarchy panel, and Asset Browser thumbnails.',
  },
  {
    id: 'material-editor',
    src: './screenshots/material_editor_v0350.png',
    repoSource: 'documentation/assets/material_editor_v0350.png',
    title: 'PBR Material Editor (.hmat) & Live FBO Preview',
    shortLabel: 'Material Editor',
    version: 'v0.36.0 capture',
    caption:
      'Dedicated Materials tab with isolated offscreen OpenGL FBO preview (Sphere/Cube/Plane), metallic/roughness/AO sliders, and texture slot bindings.',
    alt: 'Horizon Studio Materials tab editing AntiqueBrass.hmat with a live spherical PBR preview, surface sliders, and albedo/normal texture slots.',
  },
  {
    id: 'gpu-profiler',
    src: './screenshots/profiler_v0370.png',
    repoSource: 'documentation/assets/profiler_v0370.png',
    title: 'Async GPU Profiler & Hardware Telemetry',
    shortLabel: 'GPU Profiler',
    version: 'v0.37.0 capture',
    caption:
      'Real-time FPS, CPU frame time, async GL_TIME_ELAPSED GPU pass breakdown (Shadow/Main), draw calls, and Win32 working-set tracking on Intel Arc 130T.',
    alt: 'Horizon Studio Profiler tab over the Sky Collector scene showing 120 FPS, CPU 8.63 ms, GPU 0.44 ms across shadow and main passes, and 2x2 live graphs.',
  },
  {
    id: 'glb-textures',
    src: './screenshots/glb_textured_v0342.png',
    repoSource: 'documentation/assets/glb_textured_v0342.png',
    title: 'Embedded GLB Texture Pipeline (cgltf)',
    shortLabel: 'GLB Importer',
    version: 'v0.34.2 capture',
    caption:
      'Importing multi-node glTF/GLB assets with decoded embedded textures, hierarchy preservation, and per-frame draw/triangle reporting.',
    alt: 'Horizon Studio showing an imported textured GLB locomotive model inside the 3D viewport with child nodes listed in the Hierarchy and profiler stats below.',
  },
];

export interface ArchiveRelease {
  version: string;
  tag: string;
  title: string;
  notes: string;
  releaseUrl: string;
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
    notes:
      'Transactional project opening with safe rollback, AssetManager::swap(), safe AssetRegistry replacement, and startup-scene failure handling.',
    releaseUrl: `${SITE.releasesUrl}/tag/v0.37.1`,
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
      'Atomic .hproj and editor_layout.ini writes, strict name/path validation, clean state reset on project switch, synced MaterialUndoPatch undo/redo, duplicate GUID/path rejection, and --run-benchmarks CSV/JSON exports.',
    releaseUrl: `${SITE.releasesUrl}/tag/v0.37.0`,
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
      'Async OpenGL 3.3 Core GL_TIME_ELAPSED query ring (GpuTimerRing), 2×2 live Profiler graphs, GL state/texture binding cache, 5 benchmark scenarios, and 5 persisted performance presets.',
    releaseUrl: `${SITE.releasesUrl}/tag/v0.36.0`,
    handbook: {
      name: 'HorizonEngine-Official-Documentation-v0.36.0.pdf',
      href: './downloads/HorizonEngine-Official-Documentation-v0.36.0.pdf',
      size: '0.32 MB (58 pages)',
      sha256: '292C1C1B11F0C09AC97FBD1A8AE51A681688F2F2C0697A503E032252D62E7387',
    },
  },
  {
    version: '0.34.0',
    tag: 'v0.34.0',
    title: 'Complete Asset Pipeline',
    notes:
      'PNG/JPEG via stb_image, glTF 2.0 & GLB via cgltf, 3-pane Asset Browser with OpenGL thumbnails and 3D wireframe preview, Asset Registry v2, and viewport drag-and-drop.',
    releaseUrl: `${SITE.releasesUrl}/tag/v0.34.0`,
    handbook: {
      name: 'HorizonEngine-Official-Documentation-v0.34.0.pdf',
      href: './downloads/HorizonEngine-Official-Documentation-v0.34.0.pdf',
      size: '0.32 MB (58 pages)',
      sha256: '122A5A6F1D8107CA4B15BAE9516BE0A293522F5B294265C0191A3B7FAE43D93D',
    },
  },
  {
    version: '0.32.0',
    tag: 'v0.32.0',
    title: 'Viewport Interaction System',
    notes:
      'Pivot-based viewport camera (RMB orbit, MMB pan, wheel zoom, F focus, Home reset), Möller–Trumbore ray picking, Move/Rotate/Scale gizmos, Local/Global toggle, and SnapCfg.',
    releaseUrl: `${SITE.releasesUrl}/tag/v0.32.0`,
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
    title: 'Stabilisation & Engineering Improvements',
    notes:
      'Pre-edit EditorHistory transactions, Unsaved Changes modal, PathResolver & AssetRegistry (.hreg GUIDs), validate-before-unload C# hot-reload, spatial-hash physics broadphase, and atomic staged exports.',
    releaseUrl: `${SITE.releasesUrl}/tag/v0.31.0`,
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
];

export const FAQ_ITEMS = [
  {
    q: 'Is Horizon Engine completely free and open source?',
    a: 'Yes. Horizon Engine and Horizon Studio are released under the permissive MIT License with no subscriptions, royalties, or paywalled core features. Horizon Drive is a separate proprietary game built on Horizon Engine and is not included in the public repository or installers.',
  },
  {
    q: 'Do I need the full .NET SDK to run Horizon Studio or play exported games?',
    a: 'No. Running Horizon Studio and playing exported games only requires the .NET 8.0 (x64) Runtime (or newer major version such as .NET 9 or .NET 10) providing hostfxr.dll. A C# compiler (Visual Studio Roslyn csc.exe or the .NET SDK) is only required when compiling C# scripts.',
  },
  {
    q: 'Which physics backends are available in v0.39.2?',
    a: 'Horizon Engine ships two backends. The built-in spatial-hash AABB/Sphere/Capsule PhysicsWorld is the runtime default. Jolt Physics v5.7.0 (MIT) is compiled ON by default (HORIZON_ENABLE_JOLT=ON) and can be selected at launch with --physics jolt or inside the Editor for static MeshShape collision, raycasts, and wheeled vehicle dynamics.',
  },
  {
    q: 'Which audio, 3D model, and texture formats are supported in v0.39.2?',
    a: 'Verified formats include .obj, .gltf, and .glb 3D models (including embedded textures and KHR_materials_pbrSpecularGlossiness conversion); .png, .jpg/.jpeg, .bmp, .tga, .ppm, and Radiance .hdr environment textures; .hmat PBR material assets; PCM .wav audio; and Windows Media Foundation decoding for .mp3, .m4a, .aac, .wma, and .flac on Win32. .fbx, .exr, and .ogg decoders are not implemented.',
  },
  {
    q: 'Is FMOD Studio required or bundled?',
    a: 'No. The built-in 32-voice stereo 44.1 kHz WaveOut software mixer with 3D spatial attenuation/panning is the default. An optional FmodAudioBackend adapter exists behind -DHORIZON_ENABLE_FMOD=ON (OFF by default), and no proprietary FMOD SDK binaries are bundled or downloaded.',
  },
  {
    q: 'Does upgrading or uninstalling remove my projects?',
    a: 'No. Keep your projects outside Program Files (for example, Documents\\Horizon Projects). Upgrades and uninstalls never delete user-created project directories.',
  },
];

export const SHOWCASE_EXAMPLES = [
  {
    id: 'sky-collector-cs',
    name: 'SkyCollectorCS',
    badge: 'Official C# Example Game',
    summary:
      'Playable 3D collectible project demonstrating .hproj configuration, PBR-lit arena geometry, trigger physics, built-in audio cues, and hot-reloadable C# scripts hosted inside .NET 8+ CoreCLR.',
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
    controls: 'WASD / Arrows move · Space jump · Collect coins · Avoid patrolling hazards',
    screenshot: './screenshots/profiler_v0370.png',
    screenshotAlt: 'Horizon Studio displaying the Sky Collector arena scene with live GPU Profiler telemetry.',
  },
  {
    id: 'first-playable',
    name: 'FirstPlayable — Sky Collector (Native)',
    badge: 'Official Native C++20 Scene',
    summary:
      'The native C++20 reference arena built directly on World, AssetManager, Mesh, Material, Light, PhysicsWorld, AudioEngine, Camera, and Editor systems—playable immediately via F5 inside Horizon Studio.',
    path: 'examples/FirstPlayable/',
    repoPath: `${SITE.repoUrl}/tree/main/examples/FirstPlayable`,
    files: ['sky_collector.hscene', 'README.md'],
    tech: ['C++20 Native', 'OpenGL 3.3 Core', 'PlayableGame', '8 Coins', '2 Hazards'],
    controls: 'WASD / Arrows move · Space jump · P pause · R restart · F5 / ESC return to editor',
  },
];

export interface DocPortalLink {
  title: string;
  description: string;
  href: string;
  kind: 'GitHub Guide' | 'PDF Handbook' | 'API Docs' | 'In-App Portal';
  external: boolean;
  internalRoute?: PageRoute;
}

export const DOC_PORTAL_LINKS: DocPortalLink[] = [
  {
    title: 'Official Technical Handbook (PDF)',
    description: '58-page v0.39.2 handbook covering setup, editor workflows, rendering, physics, audio, and scripting.',
    href: SITE.handbookFile,
    kind: 'PDF Handbook',
    external: false,
  },
  {
    title: 'Getting Started & Installation',
    description: 'System requirements, Windows setup, building from source, and creating your first project.',
    href: `${SITE.docsBlobBase}/getting-started/installation.md`,
    kind: 'GitHub Guide',
    external: true,
  },
  {
    title: 'Tutorials',
    description: 'Step-by-step guides for C# collectible gameplay, GLB & PBR materials, and audio/profiling.',
    href: `${SITE.docsBlobBase}/tutorials/01-collectible-game-cs.md`,
    kind: 'GitHub Guide',
    external: true,
  },
  {
    title: 'Engine Architecture',
    description: 'Subsystem ownership, rendering pipeline, Jolt Physics, Audio/FMOD, ABI v4, and WorldGen docs.',
    href: `${SITE.docsBlobBase}/architecture/overview.md`,
    kind: 'GitHub Guide',
    external: true,
  },
  {
    title: 'C++ & C# API Reference Portal',
    description: 'Doxygen C++20 header documentation and DocFX managed Horizon.Core XML API portal.',
    href: `${SITE.docsBlobBase}/api/index.md`,
    kind: 'API Docs',
    external: true,
  },
  {
    title: 'Developer Guide & CLI Reference',
    description: 'C++ extension rules, C# scripting workflow, CLI flags, CTest suites, and release packaging.',
    href: `${SITE.docsBlobBase}/developer-guide/cli-reference.md`,
    kind: 'GitHub Guide',
    external: true,
  },
];
