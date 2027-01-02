"""Part VII — Advanced Information (Chapters 25–29)."""

PART = {
    "key": "part7",
    "part_num": "Part VII",
    "title": "Advanced Information",
    "subtitle": "File formats, CLI usage, performance tuning on integrated GPUs, troubleshooting, and honest roadmap.",
    "intro": (
        "This part serves as the technical deep dive for power users, educators, and engine contributors: "
        "exact plain-text file format specifications, every verified CLI switch, practical optimization tips, "
        "diagnostic tables, and an honest summary of current limitations and future directions."
    ),
    "chapters": [
        {
            "num": 25,
            "key": "ch25",
            "title": "Project Structure and File Formats",
            "blocks": [
                ("lead", "All Horizon Engine metadata formats are clean, human-readable text files designed for easy inspection, debugging, and Git version control."),
                ("h2", "25.1 Project File (<code>.hproj</code> — <code>HORIZON_PROJECT 1</code>)"),
                ("code", "hproj",
                 "HORIZON_PROJECT 1\n"
                 "NAME \"SkyCollectorCS\"\n"
                 "VERSION \"0.39.2\"\n"
                 "ENGINE_VERSION \"0.39.2\"\n"
                 "ASSET_REGISTRY \"asset_registry.hreg\"\n"
                 "STARTUP_SCENE \"sky_collector_cs.hscene\"\n"
                 "ASSETS_DIR \"assets\"\n"
                 "SCENES_DIR \".\"\n"
                 "SCRIPTS_DIR \".\"\n"
                 "SCRIPT_ASSEMBLY \"scripts/SkyCollectorCS.Scripts.dll\"\n"
                 "WINDOW 1280 720\n"
                 "QUALITY medium\n"
                 "END_PROJECT",
                 "examples/SkyCollectorCS/SkyCollectorCS.hproj format"),
                ("h2", "25.2 Scene File (<code>.hscene</code> — <code>HORIZON_SCENE 2</code>)"),
                ("p", "Fully backwards compatible with <code>HORIZON_SCENE 1</code>. Saves atomically via temporary file + rename. Supports <code>AMBIENT</code>, <code>OBJECT</code>, <code>TAG</code>, <code>POSITION</code>, <code>ROTATION</code>, <code>SCALE</code>, <code>COLOR</code>, <code>MATERIAL</code>, PBR extensions, <code>MESH</code>, <code>LIGHT</code>, <code>PHYSICS</code>, <code>AUDIO</code>, <code>SCRIPT</code>, and <code>SCRIPT_FIELD</code>:"),
                ("code", "hscene",
                 "HORIZON_SCENE 2\n"
                 "AMBIENT 0.45 0.58 0.8 0.35\n"
                 "OBJECT 5 \"Coin_1\"\n"
                 "TAG \"coin\"\n"
                 "POSITION 0 0.9 1.5\n"
                 "MESH pyramid\n"
                 "PHYSICS static 1 1 0.2 0.5 0 0 0 0.5 0.5 0.5 1 1\n"
                 "SCRIPT \"SkyCollectorCS.CoinSpinner\" 1 2\n"
                 "SCRIPT_FIELD \"SpinSpeed\" float 125\n"
                 "SCRIPT_FIELD \"ScoreValue\" int 100\n"
                 "END_OBJECT",
                 "Excerpt from sky_collector_cs.hscene"),
                ("h2", "25.3 Other Horizon Files"),
                ("table",
                 ["File / Extension", "Format", "Purpose"],
                 [
                     ["<code>asset_registry.hreg</code>", "<code>HORIZON_ASSET_REGISTRY 2</code>", "Maps stable FNV-1a GUIDs to normalized relative paths, types, hashes, write ticks, dependencies, import settings, and missing flags (rejects duplicate GUIDs/paths; v1 compatible)."],
                     ["<code>*.hmat</code>", "<code>HORIZON_MATERIAL 1</code>", "Reusable PBR material asset storing surface values, emission, 4 relative texture slots, UV scale/offset, filter/wrap modes, and stable GUID (atomic save + synced undo/redo)."],
                     ["<code>*.hprefab</code>", "Text prefab record", "Reusable entity blueprint preserving transform, PBR material, textures, light, physics, audio, and scripts."],
                     ["<code>editor_layout.ini</code>", "<code>HORIZON_LAYOUT 1</code>", "Atomically persists sidebar widths, bottom drawer height/tab (including Materials), visibility flags, Asset Browser view/sort, and snap settings."],
                     ["<code>preferences.ini</code>", "<code>HORIZON_PREFS 1</code>", "Stored in <code>%LOCALAPPDATA%\\HorizonEngine\\</code>: Welcome Screen preference, default project storage dir, recent projects, quality preset, custom overrides, and profiler history length."],
                     ["<code>export_manifest.txt</code>", "Key–value report", "Records actual export version, profile, source exe, UTC timestamp, requirements, asset count, and status."],
                     ["<code>Horizon.runtimeconfig.json</code>", "JSON", "Configures CoreCLR to target <code>net8.0</code> with <code>rollForward: LatestMajor</code>."],
                 ],
                 [0.28, 0.26, 0.46]),
            ],
        },
        {
            "num": 26,
            "key": "ch26",
            "title": "Command-Line Usage",
            "blocks": [
                ("lead", "Below are <b>all</b> command-line arguments verified directly inside <code>src/main.cpp</code>. Arguments not listed here are not implemented."),
                ("table",
                 ["Flag", "Arguments", "Behavior"],
                 [
                     ["<i>(none)</i>", "—", "Launches <b>Horizon Studio</b> editor at 1280×720."],
                     ["<code>--game</code>", "<code>&lt;path.hproj&gt;</code>", "Launches directly into <b>Standalone Game Mode</b> (no editor chrome), loads project &amp; startup scene, exits with code <code>1</code> on failure."],
                     ["<code>--project</code>", "<code>&lt;path.hproj&gt;</code>", "Opens a project directly inside <b>Horizon Studio Editor</b> (transactional load; reports error without demo fallback if startup scene fails)."],
                     ["<code>--scene</code>", "<code>&lt;path.hscene&gt;</code>", "Opens a specific scene directly in Horizon Studio (reports error popup if load fails)."],
                     ["<code>--run-benchmarks</code>", "<code>&lt;outDir&gt;</code>", "Runs all 5 reproducible GPU benchmark scenarios (<code>Empty</code>, <code>Locomotive55Mesh</code>, <code>LargeObjectCount</code>, <code>TextureHeavy</code>, <code>MaterialHeavy</code>), restores original world, and exports CSV/JSON."],
                     ["<code>--physics</code>", "<code>horizon|jolt</code>", "Selects the runtime physics backend (<code>horizon</code> default built-in AABB backend, or <code>jolt</code> Jolt Physics v5.7.0 backend; exits with code <code>1</code> on unknown value)."],
                     ["<code>--version</code>", "—", "Prints <code>Horizon Engine 0.39.2</code> and exits immediately with code <code>0</code>."],
                 ],
                 [0.18, 0.24, 0.58]),
                ("code", "powershell",
                 "Horizon.exe\n"
                 "Horizon.exe --version\n"
                 "Horizon.exe --project \"examples\\SkyCollectorCS\\SkyCollectorCS.hproj\"\n"
                 "Horizon.exe --game \"examples\\SkyCollectorCS\\SkyCollectorCS.hproj\"\n"
                 "Horizon.exe --scene \"examples\\FirstPlayable\\sky_collector.hscene\"\n"
                 "Horizon.exe --physics jolt\n"
                 "Horizon.exe --run-benchmarks \"out\\benchmarks\\v0.39.2\"",
                 "Verified Horizon.exe command-line examples"),
                ("callout", "NOTE", "<code>Horizon.exe</code> accepts <code>--project</code> for Editor Mode, <code>--game</code> for Standalone Play Mode, <code>--scene</code> for direct scene load, <code>--physics horizon|jolt</code> for backend selection, <code>--run-benchmarks &lt;outDir&gt;</code> for automated hardware benchmarking, and <code>--version</code>. It does <b>not</b> accept a bare positional <code>.hproj</code> filename."),
            ],
        },
        {
            "num": 27,
            "key": "ch27",
            "title": "Performance Optimization",
            "blocks": [
                ("lead", "Horizon Engine is built for modest PCs and integrated graphics. Rather than quoting synthetic benchmarks, here are practical, source-backed optimization techniques you can measure directly in the <b>Profiler</b> tab."),
                ("ul", [
                    "<b>Start on the right quality preset:</b> Switch integrated Intel laptops to <b>Low</b> (skips shadow pass, PBR, skybox, Soft Glow) or <b>Medium</b> (1024×1024 shadows, 4 point lights). Reserve <b>High</b> (2048×2048 shadows, 8 point lights, Soft Glow) for capable GPUs.",
                    "<b>Watch <code>droppedPointLights</code>:</b> Keep active point lights within your preset budget (4 on Medium, 8 on High) so lighting stays predictable and fast.",
                    "<b>Tune physics broadphase cell size:</b> The default spatial-hash cell size is <code>4.0</code> units. If your game world uses very large or tiny objects, tune <code>PhysicsWorld::setBroadphaseCellSize()</code> to roughly 2× the average body size.",
                    "<b>Use <code>Static</code> bodies for scenery:</b> Floors, walls, and platforms that never move should always be <code>Static</code> (and use <code>isTrigger</code> only where overlaps are needed).",
                    "<b>Optimize textures &amp; meshes:</b> Keep textures reasonably sized (e.g., 256–1024 px rather than 4096–8192 px) and keep <code>.obj</code> meshes compact—uncompressed BMP/TGA textures consume memory proportionally to width × height × 4 bytes.",
                    "<b>Profile with VSync awareness:</b> With VSync ON (default), FPS caps at your monitor refresh rate (e.g., 60 Hz). Check <b>Frame ms</b> rather than FPS alone to measure real workload headroom.",
                    "<b>Avoid heavy allocations in <code>Update()</code>:</b> Cache entity references (like <code>GameManager</code>) in <code>Start()</code> rather than calling <code>Scene.FindByName()</code> every frame.",
                ]),
            ],
        },
        {
            "num": 28,
            "key": "ch28",
            "title": "Troubleshooting",
            "blocks": [
                ("lead", "Quick symptom → cause → verified solution guide for common installation, editor, asset, scripting, and export issues."),
                ("table",
                 ["Symptom", "Possible Cause", "Verified Solution"],
                 [
                     ["Setup says compatible .NET Runtime not found", "Missing x64 <code>Microsoft.NETCore.App</code> ≥ 8 or <code>hostfxr.dll</code>", "Install x64 .NET 8.0 Runtime (or newer major) from Microsoft; verify via <code>dotnet --list-runtimes</code>."],
                     ["Setup blocks directory selection", "Target folder is non-empty and does not contain <code>Horizon.exe</code>", "Choose an empty folder or your existing Horizon Engine install directory."],
                     ["Editor won't start / GL error", "GPU driver lacks OpenGL 3.3 Core", "Update GPU drivers; test on discrete GPU if available."],
                     ["Shortcuts don't work", "Keyboard focus is inside an ImGui text box", "Click outside the text input field (<code>WantCaptureKeyboard</code> protection is intentional)."],
                     ["C# script won't compile", "No Roslyn <code>csc.exe</code> or .NET SDK found", "Install VS Build Tools (Roslyn) or .NET 8+ SDK, or set <code>HORIZON_CSC</code> env var."],
                     ["Hot-reload failed silently?", "Check Console / Scripting diagnostics", "v0.31 preserves your previous working assembly on failed reload—fix compile error and reload."],
                     ["Export fails with missing script DLL", "Configured <code>SCRIPT_ASSEMBLY</code> not yet compiled", "Compile the project's <code>.Scripts.dll</code> before exporting; v0.31 treats missing required scripts as a hard error."],
                     ["Asset shows in missing list", "File deleted/moved or path outside project root", "Restore the file inside <code>assets/</code> and click <b>Reimport Changed</b>."],
                 ],
                 [0.28, 0.30, 0.42]),
            ],
        },
        {
            "num": 29,
            "key": "ch29",
            "title": "Known Limitations and Roadmap",
            "blocks": [
                ("lead", "Transparency builds trust. Below is the honest status of what Horizon Engine v0.39.2 does <b>not</b> include today, alongside planned future milestones (see <code>docs/ROADMAP.md</code>; no promised release dates)."),
                ("h2", "29.1 Current Known Limitations (v0.39.2)"),
                ("table",
                 ["Area", "Current Limitation"],
                 [
                     ["Rendering", "<b>Soft Glow</b> is a single-pass bright-threshold lift, <b>not</b> multi-pass HDR separable Gaussian blur bloom. Max 8 active point lights."],
                     ["Physics", "Built-in collider backend uses axis-aligned AABBs. Optional <b>Jolt Physics v5.7.0</b> backend adds rigid bodies, mesh shapes, raycasts, and wheeled vehicle dynamics."],
                     ["Editor UI", "Dear ImGui <code>v1.91.9b</code> master branch (no floating <code>docking</code> branch); uses resizable split panes saved in <code>editor_layout.ini</code>."],
                     ["In-Game UI", "No built-in visual 2D Canvas/HUD widget editor for player score overlays."],
                     ["C# Scripting", "No built-in breakpoint debugger (use <code>/debug:portable</code> PDBs externally). CoreCLR ABI v4 exposes transforms, input, physics, and vehicle telemetry APIs."],
                     ["Asset Formats", "No <code>.fbx</code> or <code>.ogg</code> decoders. Supported: <code>.obj</code>, <code>.gltf</code>, <code>.glb</code>, <code>.png</code>, <code>.jpg</code>/<code>.jpeg</code>, <code>.bmp</code>, <code>.tga</code>, <code>.ppm</code>, <code>.hmat</code>, PCM <code>.wav</code>, and Win32 Media Foundation audio (<code>.mp3</code>, <code>.m4a</code>, <code>.aac</code>, <code>.wma</code>, <code>.flac</code>). <code>AnimationSystem</code> implements glTF keyframe/CPU-skinning evaluation in C++, but is not yet wired into Editor UI or main <code>Renderer</code> draw calls."],
                     ["Audio", "Public releases ship with the built-in 32-voice stereo 44.1 kHz WaveOut mixer (<code>winmm</code>) + Windows Media Foundation decoder. An optional compile-time FMOD Studio adapter (<code>HORIZON_ENABLE_FMOD=OFF</code>) is provided without bundled proprietary SDK files."],
                     ["Packaging", "Unsigned local installer (no Authenticode certificate yet). Proprietary commercial games such as Horizon Drive are distributed separately and excluded from the public engine installer."],
                     ["Verification", "CTest suites verified in Release &amp; Debug (MSVC <code>/W4</code>); real GPU profiling verified on Intel Arc 130T (v0.34.1–v0.39.2)."],
                 ],
                 [0.18, 0.82]),
                ("h2", "29.2 Future Roadmap"),
                ("ul", [
                    "<b>Completed:</b> <b>v0.32.0</b> (Viewport Interaction), <b>v0.33.0</b> (Editor Refinement), <b>v0.34.0–v0.34.2</b> (Asset Pipeline, Welcome Screen, Embedded GLB Textures), <b>v0.35.0</b> (Material Editor &amp; <code>.hmat</code>), <b>v0.36.0</b> (Async GPU Profiler &amp; Benchmarks), <b>v0.37.0–v0.37.1</b> (Stability, Synced Undo/Redo &amp; Transactional Project Open), <b>v0.38.0</b> (GPU Instancing, Frustum Culling &amp; LOD), <b>v0.39.0–v0.39.2</b> (Vehicle Physics, Jolt v5.7.0 Backend, Hybrid Audio Architecture &amp; C-ABI v4).",
                    "<b>Planned:</b> Extended editor tooling, visual UI layout tools, richer C# diagnostics/IDE integration, build presets, automated pre-export validation, and Linux/macOS packaging exploration.",
                ]),
            ],
        },
    ],
}
