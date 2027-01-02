"""Part I — Foundations, Installation & Editor Workflow (Chapters 1–3)."""

PART = {
    "key": "part1",
    "part_num": "Part I",
    "title": "Foundations & Workflow",
    "subtitle": "Engine philosophy, installation, source builds, and Horizon Studio",
    "intro": (
        "Horizon Engine pairs a compact native C++20 core with a modern desktop editor, "
        "OpenGL 3.3 Core PBR rendering, optional Jolt Physics v5.7.0, built-in spatial audio, "
        "and real .NET 8+ CoreCLR C# scripting. Part I introduces the engine honestly and walks "
        "from installation through your first project and daily Horizon Studio workflow."
    ),
    "chapters": [
        {
            "num": 1,
            "key": "ch01",
            "title": "Introduction & Engine Philosophy",
            "blocks": [
                ("lead", "<b>Horizon Engine (v0.39.2)</b> is a free, open-source (MIT-licensed) 3D game engine and desktop editor designed to run smoothly on integrated GPUs and modest Windows x64 hardware without sacrificing a real native C++20 architecture."),
                ("h2", "1.1 Core Design Principles"),
                ("ul", [
                    "<b>Lightweight first:</b> Targets OpenGL 3.3 Core so integrated GPUs (such as Intel Arc 130T and Intel UHD) render comfortably without requiring Vulkan, DX12, or dedicated VRAM.",
                    "<b>Clean native/managed boundary:</b> Performance-critical rendering, physics, audio, and asset pipelines stay in C++20 while gameplay logic runs in safe C# over a stable <b>C-ABI v4</b> contract.",
                    "<b>Explicit contracts &amp; honesty:</b> Missing dependencies, unsupported formats, and incomplete integrations are documented and reported openly rather than masked by silent fallbacks.",
                    "<b>Strict product separation:</b> Horizon Engine and Horizon Studio are open-source (MIT). Commercial games built with the engine are separate and their proprietary assets, models, maps, and audio recordings are <i>never</i> included in the public repository or installers.",
                ]),
                ("h2", "1.2 Technology Stack Summary"),
                ("table",
                 ["Layer", "Technology", "Default / Status", "License"],
                 [
                     ["Core Engine", "C++20, CMake 3.20+, MSVC /W4", "Implemented", "MIT"],
                     ["Graphics", "OpenGL 3.3 Core, GLAD, GLFW 3.4", "Implemented", "MIT / zlib"],
                     ["Editor UI", "Dear ImGui v1.91.9b (non-docking split panes)", "Implemented", "MIT"],
                     ["Assets &amp; Images", "<code>cgltf</code>, <code>stb_image</code>, <code>stb_image_write</code>", "Implemented", "MIT / Public Domain"],
                     ["Scripting", "C# (.NET 8+ CoreCLR via <code>hostfxr</code>)", "ABI v4 (Implemented)", "MIT"],
                     ["Physics", "Built-in AABB backend + Jolt Physics v5.7.0", "Jolt compiled ON; runtime default <code>horizon</code>", "MIT"],
                     ["Audio", "32-voice WinMM mixer + Win32 Media Foundation", "Built-in default; FMOD adapter OFF", "MIT / OS"],
                     ["Packaging", "PowerShell + Inno Setup 6", "Implemented", "Inno Setup License"],
                 ],
                 [0.18, 0.36, 0.28, 0.18]),
                ("h2", "1.3 Capability Status at a Glance"),
                ("callout", "STATUS",
                 "<b>Implemented in Editor &amp; Runtime:</b> PBR forward renderer, shadow mapping, 3-pane Asset Browser, "
                 "<code>.hmat</code> material editor, Asset Registry v2, C# ABI v4 hot-reload, built-in audio mixer, GPU profiler, "
                 "and atomic staged game export.<br/>"
                 "<b>Library / C++ Only (no Editor tab yet):</b> <code>AnimationSystem</code> CPU skinning, "
                 "<code>ProceduralWorldManager</code> chunk streaming, <code>Vehicle</code>/<code>VFX</code>/<code>HUD</code> reusable C++ modules.<br/>"
                 "<b>Optional / Limited:</b> FMOD Studio adapter (<code>HORIZON_ENABLE_FMOD=OFF</code>), single-pass <code>Soft Glow</code> "
                 "(not Gaussian bloom), no <code>.fbx</code> or <code>.ogg</code> decoder, and no embedded C# breakpoint debugger."),
                ("h2", "1.4 Canonical Documentation Map"),
                ("p", "This handbook mirrors the canonical Phase 2 Markdown structure under <code>docs/index.md</code> (38 public documents organized into <code>getting-started/</code>, <code>manual/</code>, <code>architecture/</code>, <code>developer-guide/</code>, <code>tutorials/</code>, and <code>troubleshooting.md</code>). Legacy top-level Markdown files remain as redirect stubs for link and installer compatibility."),
            ],
        },
        {
            "num": 2,
            "key": "ch02",
            "title": "Installation, Source Build & First Project",
            "blocks": [
                ("h2", "2.1 System Requirements"),
                ("table",
                 ["Component", "Minimum", "Recommended"],
                 [
                     ["Operating System", "Windows 10 (64-bit / x64)", "Windows 11 (64-bit / x64)"],
                     ["Processor", "Dual-core x64 CPU", "Quad-core+ x64 CPU"],
                     ["Memory", "4 GB RAM", "8–16 GB RAM"],
                     ["Graphics", "OpenGL 3.3 Core compatible GPU", "Modern integrated (Intel Arc) or dedicated GPU"],
                     ["Disk Space", "~150 MB free", "1 GB+ for projects, caches &amp; builds"],
                     [".NET Runtime", ".NET 8.0+ x64 Runtime (<code>hostfxr.dll</code>)", ".NET 8/9/10 SDK (needed to compile new C# scripts)"],
                 ],
                 [0.24, 0.36, 0.40]),
                ("callout", "NOTE",
                 "<code>managed/Horizon.runtimeconfig.json</code> targets <code>net8.0</code> with <code>rollForward: LatestMajor</code>. "
                 "Playing exported games or opening Horizon Studio requires only the <b>.NET 8+ Runtime</b> — the full SDK is only needed when compiling new custom C# scripts."),
                ("h2", "2.2 Installing the Prebuilt Release"),
                ("ol", [
                    "Download <code>HorizonEngine-0.39.2-Setup.exe</code> from the official GitHub Releases page (<code>AdityaBisht-Coder/Horizon-development</code>).",
                    "Verify the SHA-256 checksum against the attached <code>checksums-v0.39.2.txt</code> file.",
                    "Run Setup (unsigned community build; Windows SmartScreen may prompt for confirmation).",
                    "Select <b>Full</b> (Editor + public <code>SkyCollectorCS</code> sample + docs) or <b>Minimal</b> (Editor &amp; runtime).",
                    "Launch <b>Horizon Studio</b> from the Start Menu. User projects under <code>Documents\\Horizon Projects</code> are never deleted on uninstall.",
                ]),
                ("h2", "2.3 Building from Source (Windows PowerShell)"),
                ("p", "Open an <b>x64 Native Tools Command Prompt for Visual Studio</b> (or initialize <code>vcvars64.bat</code>) so <code>cl.exe</code> is on <code>PATH</code>. Public builds leave <code>HORIZON_ENABLE_FMOD=OFF</code> and compile Jolt Physics v5.7.0 <code>ON</code> by default:"),
                ("code", "powershell",
                 "git clone https://github.com/AdityaBisht-Coder/Horizon-development.git\n"
                 "cd Horizon-development\n"
                 "\n"
                 "# Configure pure open-source Release build (Jolt ON, FMOD OFF)\n"
                 "cmake -S . -B build/release_nofmod -G \"NMake Makefiles\" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF\n"
                 "cmake --build build/release_nofmod --target Horizon\n"
                 "\n"
                 "# Verify binary version & launch Editor\n"
                 ".\\build\\release_nofmod\\Horizon.exe --version\n"
                 ".\\build\\release_nofmod\\Horizon.exe",
                 "Windows x64 Source Build"),
                ("callout", "TIP",
                 "To run all 39 automated CTest suites, build the <b>entire</b> CMake directory without <code>--target Horizon</code> (see Chapter 16)."),
                ("h2", "2.4 End-to-End Development Workflow & Welcome Screen"),
                ("diagram", "dev_workflow"),
                ("figure", "welcome_screen_v0341.png",
                 "Figure 2.2 — Real Horizon Studio Welcome Screen (public capture from the v0.34.1 UI series; layout and Antique Brass palette remain current in v0.39.2). Displays Create/Open Project, default Project Storage, Recent Projects, and Documentation links.",
                 205),
                ("h2", "2.5 Creating or Opening Your First Project"),
                ("p", "From the Welcome Screen click <b>Create New Project</b>, pick a destination folder, and choose either <b>Empty 3D (PBR)</b> or <b>Sky Collector (C#)</b>. To launch the public C# sample directly from the command line:"),
                ("code", "powershell",
                 "# Open SkyCollectorCS inside Horizon Studio Editor\n"
                 ".\\build\\release\\Horizon.exe --project examples\\SkyCollectorCS\\SkyCollectorCS.hproj\n"
                 "\n"
                 "# Run SkyCollectorCS directly as a standalone game\n"
                 ".\\build\\release\\Horizon.exe --game examples\\SkyCollectorCS\\SkyCollectorCS.hproj",
                 "Launching the Public Sample"),
                ("callout", "WARNING",
                 "<code>src/main.cpp</code> parses explicit <code>--flag value</code> pairs only. Passing a bare positional path (<code>Horizon.exe MyGame.hproj</code>) is ignored and opens the default editor window."),
            ],
        },
        {
            "num": 3,
            "key": "ch03",
            "title": "Horizon Studio Editor Workflow",
            "blocks": [
                ("lead", "Horizon Studio uses a calm, high-contrast industrial palette: <b>Graphite</b> (<code>#16171A</code>), <b>Dark Charcoal</b> (<code>#1F2126</code>), <b>Antique Brass</b> (<code>#C59B4E</code>), and <b>Warm Silver</b> (<code>#C8C4BC</code>). All workspace panels resize via 5 px splitters and persist in <code>editor_layout.ini</code> (<code>HORIZON_LAYOUT 1</code>), kept strictly separate from <code>.hscene</code> files."),
                ("figure", "editor_v034_populated.png",
                 "Figure 3.1 — Real Horizon Studio main workspace (public v0.34.0 capture): top toolbar, resizable Hierarchy panel, Scene Viewport with grid and Move gizmo, Inspector, and 3-pane Asset Browser displaying obelisk.obj, brass_checker, and steel_grid thumbnails.",
                 210),
                ("h2", "3.1 Core Panels & Layout Persistence"),
                ("ul", [
                    "<b>Hierarchy (<code>Ctrl+1</code>):</b> Recursive scene-graph tree with drag-and-drop parenting (cycles blocked by <code>World::canReparent()</code>), inline rename (<code>F2</code>), search with parent breadcrumbs (<code>Ctrl+F</code>), and multi-selection (<code>Ctrl+Click</code>, <code>Shift+Click</code>).",
                    "<b>Scene Viewport:</b> Live OpenGL 3.3 FBO viewport supporting ray-pick selection, Move/Rotate/Scale gizmos, grid, and direct drag-and-drop of models, textures, prefabs, and scenes from the Asset Browser.",
                    "<b>Inspector (<code>Ctrl+2</code>):</b> Multi-object mixed-value editing for Visibility, Transform (single undo transaction per drag), PBR Material, Light, Physics, Audio Source, and C# <code>[SerializeField]</code> fields.",
                    "<b>Bottom Drawer (<code>Ctrl+3</code>):</b> Tabbed workspace hosting <b>Assets</b> (3-pane browser), <b>Materials</b> (<code>.hmat</code> editor), <b>Console</b>, <b>Profiler</b>, <b>C# Scripting</b>, <b>Build &amp; Export</b>, and <b>Graphics &amp; Lighting</b>.",
                    "<b>Reset Layout:</b> Choose <b>View → Reset Workspace Layout</b> anytime to recover default split sizes.",
                ]),
                ("h2", "3.2 Viewport Camera & Keyboard Shortcuts"),
                ("table",
                 ["Input", "Action"],
                 [
                     ["<code>RMB + Drag</code>", "Orbit camera around pivot (clamped to [-89°, +89°])"],
                     ["<code>MMB + Drag</code>", "Pan camera along view plane"],
                     ["<code>Mouse Wheel</code>", "Smooth exponential zoom (or <code>orthoSize</code> in Orthographic mode)"],
                     ["<code>Q / W / E / R</code>", "Select / Move / Rotate / Scale gizmo tool"],
                     ["<code>F / Home</code>", "Focus selected object bounds / Reset scene camera"],
                     ["<code>Left-Click / Ctrl+Click</code>", "Ray-pick select / Toggle multi-selection"],
                     ["<code>Escape</code>", "Cancel active gizmo drag and restore pre-drag transform"],
                     ["<code>Ctrl+S / Ctrl+Z / Ctrl+Y</code>", "Save scene / Undo / Redo"],
                     ["<code>Ctrl+D / Delete / F2</code>", "Duplicate / Delete / Inline rename selected entity"],
                     ["<code>Ctrl+F / Ctrl+1..3</code>", "Search Hierarchy / Toggle Hierarchy, Inspector, Bottom Drawer"],
                     ["<code>F5</code>", "Enter / exit Play Mode (live scripts &amp; physics)"],
                     ["<code>Tab</code>", "Toggle optional legacy free-fly capture (<code>WASD/EQ</code> + mouse)"],
                 ],
                 [0.34, 0.66]),
                ("callout", "TIP",
                 "Every viewport shortcut respects <code>ImGui::GetIO().WantCaptureKeyboard || WantTextInput</code>, so typing in search boxes or Inspector fields never triggers accidental camera moves or Play Mode toggles."),
                ("figure", "editor_v034_capture.png",
                 "Figure 3.2 — Real Horizon Studio viewport displaying the public Sky Collector arena scene with transform gizmo axes, lit platforms, and active Move tool.",
                 190),
                ("h2", "3.3 Reliable Project Opening & Error Handling"),
                ("p", "Since v0.37.1, <code>ProjectManager::openProjectTransactional()</code> and <code>Editor::openProjectByPath()</code> enforce strict failure semantics: a failed configuration load or missing startup scene never returns success, never clears the welcome-screen error state, and never silently replaces the failed project with the default demo scene. Existing <code>asset_registry.hreg</code> files are preserved if transactional persistence fails."),
            ],
        },
    ],
}
