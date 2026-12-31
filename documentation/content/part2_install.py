"""Part II — Installation and Setup (Chapters 4–6)."""

PART = {
    "key": "part2",
    "part_num": "Part II",
    "title": "Installation and Setup",
    "subtitle": "System requirements, guided Windows installation, .NET runtime detection, and installed files.",
    "intro": (
        "This part walks you through verifying your PC's compatibility, installing Horizon Engine v0.39.2 "
        "using the official Windows Setup Wizard, understanding the required .NET Runtime versus optional "
        "C# compiler tooling, and navigating the installed folder layout."
    ),
    "chapters": [
        {
            "num": 4,
            "key": "ch04",
            "title": "System Requirements",
            "blocks": [
                ("lead", "Before installing Horizon Engine, check whether your computer meets the verified minimum requirements. Horizon is designed to stay lightweight and run comfortably on everyday Windows laptops and integrated graphics."),
                ("h2", "4.1 Verified Minimum Requirements"),
                ("table",
                 ["Component", "Verified Requirement", "Notes"],
                 [
                     ["Operating System", "<b>Windows 10 or Windows 11 (64-bit / x64)</b>", "Enforced by installer (<code>MinVersion=10.0</code>, <code>x64compatible</code>)."],
                     ["Graphics API / GPU", "<b>OpenGL 3.3 Core</b> compatible GPU", "Works on integrated Intel UHD/HD Graphics and discrete GPUs. Use the <code>Low</code> preset for oldest hardware."],
                     ["C# Runtime Dependency", "<b>.NET 8.0 (x64) Runtime</b> or newer major (.NET 9 / 10)", "Must include <code>Microsoft.NETCore.App</code> and <code>hostfxr.dll</code>. Matches <code>Horizon.runtimeconfig.json</code> (<code>rollForward: LatestMajor</code>)."],
                     ["Installer Disk Space", "~<b>10 MB</b> for engine files (Windows x64 installer)", "Extra space needed for your own projects, models, textures, and exported games."],
                 ],
                 [0.24, 0.36, 0.40]),
                ("h2", "4.2 Recommended Specifications (General Guidance)"),
                ("p", "The repository does <i>not</i> enforce strict hardware benchmark cutoffs for CPU or RAM. As practical guidance for comfortable 3D editing and C# script compilation:"),
                ("ul", [
                    "<b>RAM:</b> 4 GB+ for editing small scenes; 8 GB+ recommended when running an IDE (VS Code / Visual Studio) alongside Horizon Studio.",
                    "<b>CPU:</b> Any modern 64-bit dual-core or quad-core processor.",
                    "<b>GPU:</b> Integrated graphics supporting OpenGL 3.3 Core for <code>Low</code>/<code>Medium</code> presets; dedicated GPU recommended for <code>High</code> (2048×2048 shadows + Soft Glow + 8 point lights).",
                    "<b>Display:</b> 1280×720 or higher (matches default window launch size in <code>src/main.cpp</code>).",
                ]),
                ("h2", "4.3 Runtime vs. Compiler Requirements (Important Distinction)"),
                ("callout", "NOTE", "<b>You do NOT need the full .NET SDK just to run Horizon Studio or play exported games.</b> Only the <b>.NET 8+ Runtime (x64)</b> is required for hosting C# scripts. A C# compiler (<b>Visual Studio Build Tools Roslyn <code>csc.exe</code></b> or the <b>.NET 8+ SDK</b>) is only required if you compile <i>new</i> C# scripts or build Horizon Engine from C++ source."),
                ("h2", "4.4 Verifying Your .NET Runtime"),
                ("p", "You can check which .NET runtimes are installed on your PC in PowerShell or Command Prompt:"),
                ("code", "powershell", "dotnet --list-runtimes\n# Look for: Microsoft.NETCore.App 8.x.x (or 9.x.x / 10.x.x)", "Check installed .NET runtimes"),
            ],
        },
        {
            "num": 5,
            "key": "ch05",
            "title": "Installing Horizon Engine",
            "blocks": [
                ("lead", "The recommended way to install Horizon Engine v0.39.2 on Windows is the official Inno Setup wizard: <b><code>HorizonEngine-0.39.2-Setup.exe</code></b> (Windows x64, SHA-256 verified at build time)."),
                ("h2", "5.1 Obtaining or Building the Installer"),
                ("p", "If you received a compiled release build, run <code>HorizonEngine-0.39.2-Setup.exe</code> directly. If you are building from the development repository with Inno Setup 6 installed, run:"),
                ("code", "powershell", "powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1", "Build HorizonEngine-0.39.2-Setup.exe"),
                ("h2", "5.2 Step-by-Step Installation Wizard"),
                ("ol", [
                    "<b>.NET Runtime Check (Automatic at Startup):</b> Before showing the wizard, Setup checks <code>HKLM64\\SOFTWARE\\dotnet\\Setup\\InstalledVersions\\x64\\sharedhost</code>, <code>%DOTNET_ROOT%</code>, and <code>C:\\Program Files\\dotnet</code> for a compatible <code>Microsoft.NETCore.App</code> (major version ≥ 8) plus <code>hostfxr.dll</code>. If missing, Setup explains the difference between Runtime and SDK, offers to open Microsoft's official .NET 8.0 download page (<code>https://dotnet.microsoft.com/en-us/download/dotnet/8.0</code>), and exits cleanly without modifying your system.",
                    "<b>Welcome Page:</b> Displays Horizon Engine v0.39.2 branding and confirms that user projects (such as <code>Documents\\Horizon Projects</code>) are never deleted during upgrades or uninstalls.",
                    "<b>License Agreement:</b> Displays the actual repository <b>MIT License</b> (<code>LICENSE</code>). You must accept the agreement to continue.",
                    "<b>Installation Directory:</b> Defaults to <code>C:\\Program Files\\Horizon Engine</code>. Paths containing spaces are fully supported. To protect your data, Setup <b>blocks</b> installation into an unrelated non-empty directory that does not already contain <code>Horizon.exe</code>.",
                    "<b>Component Selection:</b> Choose between <i>Full installation (recommended)</i>, <i>Minimal installation (Core only)</i>, or <i>Custom</i>: <b>Core</b> (required), <b>Example Projects</b> (optional, includes <code>SkyCollectorCS</code>), and <b>Documentation</b> (optional).",
                    "<b>Start Menu Folder:</b> Defaults to <code>Horizon Engine</code>. Creates shortcuts for <i>Horizon Studio</i>, <i>SkyCollectorCS Example Game</i> (if selected), <i>Documentation</i> (if selected), and <i>Uninstall Horizon Engine</i>.",
                    "<b>Additional Tasks:</b> Optional unchecked checkboxes to (a) create a <b>Desktop shortcut</b> for Horizon Studio and (b) associate <b><code>.hproj</code></b> files with Horizon Engine (opens standalone <b>Play Game</b> mode via <code>Horizon.exe --game \"%1\"</code>).",
                    "<b>Ready to Install &amp; Progress:</b> Reviews your selections, detected .NET Runtime version, and any previous Horizon installation found. All install steps are logged to <code>%TEMP%\\Setup Log *.txt</code> (<code>SetupLogging=yes</code>).",
                    "<b>Completion Page:</b> Keep <b>Launch Horizon Studio</b> checked and click <b>Finish</b> to open the editor for the first time.",
                ]),
                ("callout", "TIP", "Because the local development installer is not Authenticode code-signed, Windows SmartScreen may show an \"Unknown publisher\" warning. Verify the SHA-256 hash or build the installer directly from source via <code>tools/build_installer.ps1</code>."),
                ("h2", "5.3 Upgrading, Repairing &amp; Uninstalling"),
                ("ul", [
                    "<b>Upgrading:</b> Running a newer installer detects the previous version via Windows Uninstall metadata (<code>AppId</code> <code>{8E6F2B91-4C3A-4D17-9F52-7C8A1D3E5B40}</code>) and prompts to upgrade while preserving user projects.",
                    "<b>Repairing / Reinstalling:</b> Running the same version (<code>0.39.2</code>) prompts to repair/reinstall cleanly. Running instances of <code>Horizon.exe</code> are detected automatically via <code>CloseApplications=yes</code>.",
                    "<b>Uninstalling:</b> Use <b>Settings → Apps → Installed apps</b>, Control Panel, or the Start Menu <b>Uninstall Horizon Engine</b> shortcut. All installed engine files, shortcuts, registry keys, and optional <code>.hproj</code> associations are removed. User projects are preserved. If <code>editor_layout.ini</code> exists in the install folder during interactive uninstall, you are asked whether to remove it (default: keep).",
                ]),
                ("callout", "WARNING", "Full transactional rollback if Setup is forcefully killed mid-copy is not implemented beyond Inno Setup's default handling and setup logs. Always let Setup complete or cancel normally."),
            ],
        },
        {
            "num": 6,
            "key": "ch06",
            "title": "Understanding the Installation Directory",
            "blocks": [
                ("lead", "After completing a Full installation, your Horizon Engine directory contains a clean, minimal set of runtime binaries, managed assemblies, optional examples, and documentation—with zero stray build caches, object files, or developer test binaries."),
                ("code", "text",
                 "Horizon Engine\\\n"
                 "├── Horizon.exe                     # Main executable (Editor + Standalone Runtime)\n"
                 "├── RunEditor.bat                   # Convenience launcher for Horizon Studio\n"
                 "├── RunSkyCollectorCS.bat           # (Optional) Launches SkyCollectorCS example game\n"
                 "├── LICENSE                         # MIT License text\n"
                 "├── README.md                       # (Optional) Project overview & quick start\n"
                 "├── CHANGELOG.md                    # (Optional) Release history (v0.13.0 -> v0.39.2)\n"
                 "├── BUILDING.md                     # (Optional) Building from C++20 source\n"
                 "├── unins000.exe / unins000.dat     # Inno Setup uninstaller & manifest\n"
                 "├── managed\\                        # Required .NET CoreCLR managed assemblies\n"
                 "│   ├── Horizon.Core.dll            # Public safe C# scripting SDK\n"
                 "│   ├── Horizon.Runtime.dll         # Collectible ALC host & exception barrier\n"
                 "│   └── Horizon.runtimeconfig.json  # net8.0 + rollForward: LatestMajor config\n"
                 "├── scripts\\                        # (Optional) Compiled example game script DLL\n"
                 "│   └── SkyCollectorCS.Scripts.dll\n"
                 "├── examples\\                       # (Optional) Reference project source\n"
                 "│   └── SkyCollectorCS\\\n"
                 "│       ├── SkyCollectorCS.hproj\n"
                 "│       ├── sky_collector_cs.hscene\n"
                 "│       ├── CoinSpinner.cs\n"
                 "│       ├── GameManager.cs\n"
                 "│       ├── HazardPatrol.cs\n"
                 "│       └── PlayerController.cs\n"
                 "└── docs\\                           # (Optional) Markdown documentation guides\n"
                 "    ├── EDITOR_GUIDE.md\n"
                 "    ├── INSTALLATION.md\n"
                 "    ├── PROJECTS_AND_EXPORT.md\n"
                 "    ├── RENDERING_AND_PHYSICS.md\n"
                 "    ├── ROADMAP.md\n"
                 "    └── SCRIPTING_SDK.md",
                 "Installed folder structure (Full installation)"),
                ("h2", "6.1 Where Should Your Own Projects Live?"),
                ("p", "<b>Do not store your personal game projects inside <code>C:\\Program Files\\Horizon Engine</code>.</b> Program Files is read-only for standard users and belongs strictly to installed engine binaries. Save your projects in a user-owned folder such as <code>Documents\\Horizon Projects\\&lt;YourGame&gt;</code>."),
                ("callout", "TIP", "Keeping projects outside the installation directory guarantees that upgrading, repairing, or uninstalling Horizon Engine will never touch your scenes, models, textures, or C# scripts."),
            ],
        },
    ],
}
