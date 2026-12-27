export const SITE = {
  name: 'Horizon Engine',
  editorName: 'Horizon Studio',
  version: '0.32.0',
  versionTag: 'v0.32.0',
  license: 'MIT',
  platform: 'Windows 10/11 (x64)',
  graphicsApi: 'OpenGL 3.3 Core',
  coreLang: 'C++20',
  scriptingLang: 'C# (.NET 8+ CoreCLR, C-ABI v2)',
  sceneFormat: 'HORIZON_SCENE 2 (v1 compatible)',
  projectFormat: 'HORIZON_PROJECT 1',
  registryFormat: 'HORIZON_ASSET_REGISTRY 1',
  repoUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development',
  releasesUrl: 'https://github.com/AdityaBisht-Coder/Horizon-development/releases',
  dotnetUrl: 'https://dotnet.microsoft.com/en-us/download/dotnet/8.0',
  innoUrl: 'https://www.innosetup.com',
  installerFile: './downloads/HorizonEngine-0.32.0-Setup.exe',
  installerName: 'HorizonEngine-0.32.0-Setup.exe',
  installerSize: '2.50 MB (2,617,572 bytes)',
  installerSha256: '825915473A597E89ED71915CCE17011125855BDD49DAFD1C082F65F8CD2C3A16',
  handbookFile: './downloads/HorizonEngine-Official-Documentation-v0.32.0.pdf',
  handbookName: 'HorizonEngine-Official-Documentation-v0.32.0.pdf',
  handbookSize: '0.32 MB (57 pages)',
  handbookSha256: 'E2EDAAC137492D2484A7F5E8F8B2BF9368BA34AA471645CF22BC614C01D47C10',
  logo: './assets/horizon-logo.png',
  testSummary: '14/14 CTest suites passing in Release & Debug (MSVC /W4)',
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
    a: 'Verified supported formats in v0.32.0 are .obj 3D models, .bmp (24/32-bit uncompressed), .tga (uncompressed and RLE), .ppm (P6 binary) textures, and uncompressed PCM .wav audio. PNG, JPEG, FBX, glTF, MP3, and OGG decoders are not implemented (PNG/JPG and glTF 2.0 are planned for v0.33.0).',
  },
  {
    q: 'Are v0.30 and v0.31 projects compatible with v0.32.0?',
    a: 'Yes. HORIZON_PROJECT 1, HORIZON_SCENE 1/2, and HORIZON_ASSET_REGISTRY 1 files remain compatible. Opening an older project automatically scans assets/, creates asset_registry.hreg, and migrates in-project absolute paths to portable relative paths.',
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
