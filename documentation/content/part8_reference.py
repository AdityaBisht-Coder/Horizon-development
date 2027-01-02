"""Part VIII — Reference (Chapters 30–35)."""

PART = {
    "key": "part8",
    "part_num": "Part VIII",
    "title": "Reference",
    "subtitle": "Glossary, verified keyboard shortcuts, C++/C# API summary, FAQ, contributing, and credits.",
    "intro": (
        "Keep this final part close as your everyday desk reference while building projects in Horizon "
        "Studio, scripting in C#, or contributing to the C++20 engine repository."
    ),
    "chapters": [
        {
            "num": 30,
            "key": "ch30",
            "title": "Glossary",
            "blocks": [
                ("table",
                 ["Term", "Definition"],
                 [
                     ["<b>AABB</b>", "Axis-Aligned Bounding Box—a collision box aligned strictly with world X/Y/Z axes (does not rotate)."],
                     ["<b>ABI (C-ABI v4)</b>", "Application Binary Interface defining the exact binary contract (<code>HorizonNativeApi</code>) between C++20 and C#."],
                     ["<b>ACES Tone Mapping</b>", "Filmic curve compressing bright HDR shading values gracefully into displayable sRGB range."],
                     ["<b>ALC (Collectible)</b>", "<code>AssemblyLoadContext</code> with <code>isCollectible: true</code> allowing C# script DLLs to unload and hot-reload."],
                     ["<b>Asset Registry</b>", "<code>asset_registry.hreg</code> manifest mapping stable FNV-1a GUIDs to project-relative asset paths and hashes."],
                     ["<b>Broadphase</b>", "Fast first physics pass (spatial-hash grid) eliminating far-apart pairs before exact narrowphase checks."],
                     ["<b>CoreCLR / hostfxr</b>", "The official .NET runtime engine loaded dynamically at runtime via Microsoft's <code>hostfxr.dll</code>."],
                     ["<b>FBO (Framebuffer)</b>", "Offscreen OpenGL render target used for the Horizon Studio viewport and directional shadow maps."],
                     ["<b>GUID</b>", "Globally Unique Identifier (stable FNV-1a hash) keeping asset references distinct even with duplicate filenames."],
                     ["<b>MTV</b>", "Minimum Translation Vector—smallest push needed to separate two overlapping physics colliders."],
                     ["<b>PBR</b>", "Physically Based Rendering (Cook-Torrance GGX) modeling light interaction via albedo, metallic, and roughness."],
                     ["<b>PCF (3×3)</b>", "Percentage-Closer Filtering—averages neighboring shadow depth samples to soften shadow edges."],
                     ["<b>Prefab (<code>.hprefab</code>)</b>", "Saved reusable template of a configured entity (components, materials, physics, scripts)."],
                     ["<b>Tombstone ID</b>", "Retired entity ID stored in <code>World::destroyedIds</code> so deleted IDs are never reused."],
                     ["<b>Trigger Volume</b>", "Collider with <code>isTrigger = true</code> that emits <code>OnTriggerEnter</code> without physical repulsion."],
                 ],
                 [0.24, 0.76]),
            ],
        },
        {
            "num": 31,
            "key": "ch31",
            "title": "Keyboard Shortcuts and Controls",
            "blocks": [
                ("lead", "Every shortcut below is verified directly against <code>src/Core/Engine.cpp</code>, <code>src/Editor/Editor.cpp</code>, and <code>src/Editor/ViewportInteraction.cpp</code>."),
                ("h2", "31.1 Editor &amp; Viewport Shortcuts (Respect ImGui Text Focus)"),
                ("table",
                 ["Shortcut", "Action"],
                 [
                     ["<code>RMB + drag</code>", "Orbit viewport camera around pivot"],
                     ["<code>MMB + drag</code>", "Pan viewport camera along view plane"],
                     ["<code>Mouse wheel</code>", "Zoom viewport camera (or Ortho size)"],
                     ["<code>F</code>", "Focus camera on selected object (scene fallback)"],
                     ["<code>Home</code>", "Reset camera to default scene view"],
                     ["<code>Left-click object</code>", "Select object via exact ray picking (empty space deselects)"],
                     ["<code>Ctrl + left-click</code>", "Toggle object in multi-selection"],
                     ["<code>Escape</code>", "Cancel active gizmo transform (or exit Horizon Studio if idle)"],
                     ["<code>Shift + Scale Drag</code>", "Uniform scaling along all axes (or use brass center cube)"],
                     ["<code>Ctrl+S</code>", "Save active scene"],
                     ["<code>Ctrl+Z</code> / <code>Ctrl+Y</code>", "Undo / Redo last edit or drag transaction"],
                     ["<code>Ctrl+D</code> / <code>Delete</code>", "Duplicate / Delete selected object(s)"],
                     ["<code>Tab</code> *(optional)*", "Toggle legacy free-fly capture (<code>WASD</code>/<code>EQ</code> + mouse)"],
                     ["<code>F5</code>", "Start / Stop Play Mode"],
                 ],
                 [0.34, 0.66]),
                ("h2", "31.2 Play Mode Controls"),
                ("table",
                 ["Control", "Action"],
                 [
                     ["<code>W / A / S / D</code> or <code>Arrow Keys</code>", "Move player"],
                     ["<code>Space</code>", "Jump (when grounded)"],
                     ["<code>P</code>", "Pause / Resume session"],
                     ["<code>R</code>", "Restart session"],
                     ["<code>F5</code>", "Stop Play Mode and restore pre-play editor world"],
                 ],
                 [0.34, 0.66]),
            ],
        },
        {
            "num": 32,
            "key": "ch32",
            "title": "API and Technical Reference",
            "blocks": [
                ("h2", "32.1 C# Public SDK (<code>Horizon.Core.dll</code>)"),
                ("table",
                 ["Type / Class", "Key Verified Members"],
                 [
                     ["<code>Vec3</code>", "<code>X, Y, Z</code>, <code>Zero, One, Up, Forward, Right</code>, <code>Length</code>, <code>LengthSquared</code>, <code>Normalized</code>, <code>Dot</code>, <code>Cross</code>, <code>Lerp</code>, <code>+ - * /</code>"],
                     ["<code>Entity</code>", "<code>Id</code>, <code>IsValid</code>, <code>Name</code>, <code>Tag</code>, <code>IsVisible</code>, <code>Transform</code>, <code>Material</code>, <code>Physics</code>, <code>GetComponent&lt;T&gt;()</code>, <code>GetComponents&lt;T&gt;()</code>, <code>Destroy()</code>"],
                     ["<code>Transform</code>", "<code>Position</code>, <code>Rotation</code>, <code>Scale</code>, <code>Translate(Vec3)</code>, <code>Rotate(Vec3)</code>"],
                     ["<code>Material</code>", "<code>Color</code>, <code>Metallic</code>, <code>Roughness</code>"],
                     ["<code>PhysicsBody</code>", "<code>Velocity</code>, <code>IsGrounded</code>"],
                     ["<code>GameBehaviour</code>", "<code>Entity</code>, <code>Transform</code>, <code>Name</code>, <code>Tag</code>, <code>Awake</code>, <code>Start</code>, <code>Update</code>, <code>FixedUpdate</code>, <code>OnCollisionEnter</code>, <code>OnTriggerEnter</code>, <code>OnDestroy</code>"],
                     ["<code>Input</code>", "<code>GetKey(KeyCode)</code>, <code>GetKeyDown(KeyCode)</code>, <code>GetKeyUp(KeyCode)</code>"],
                     ["<code>Time</code>", "<code>DeltaTime</code>, <code>FixedDeltaTime</code>, <code>ElapsedTime</code>, <code>FrameCount</code>"],
                     ["<code>Debug</code>", "<code>Log(obj)</code>, <code>LogWarning(obj)</code>, <code>LogError(obj)</code>"],
                     ["<code>Audio</code>", "<code>Play(clip, vol)</code>, <code>Play(clip, vol, AudioChannel)</code> (<code>SFX</code>, <code>Music</code>, <code>UI</code>)"],
                     ["<code>Physics</code>", "<code>Raycast(origin, dir, out HitResult, maxDist, ignoreId, mask)</code>"],
                     ["<code>Scene</code>", "<code>EntityCount</code>, <code>FindByName</code>, <code>FindByTag</code>, <code>FindAllByTag</code>, <code>CreateObject</code>, <code>DestroyObject</code>"],
                 ],
                 [0.24, 0.76]),
                ("h2", "32.2 Key C++20 Engine Classes (<code>include/horizon/</code>)"),
                ("table",
                 ["Header / Class", "Core Responsibilities"],
                 [
                     ["<code>Engine</code>", "<code>initialize(w, h, title, options)</code>, <code>run()</code>, <code>shutdown()</code> (explicit <code>EngineInitStage</code>)"],
                     ["<code>World</code>", "<code>createObject</code>, <code>removeObject</code>, <code>isEntityAlive</code>, <code>wasEntityDestroyed</code>, <code>findObjectById</code>, <code>duplicateObject</code>, <code>cloneInto</code>, <code>getWorldModelMatrix</code>"],
                     ["<code>EditorHistory</code>", "<code>pushSnapshot</code>, <code>beginTransaction</code>, <code>commitTransaction</code>, <code>cancelTransaction</code>, <code>undo</code>, <code>redo</code>"],
                     ["<code>ViewportInteraction</code>", "<code>invertMat4</code>, <code>screenToRay</code>, <code>pickSceneEntity</code>, <code>hitTestMove/Rotate/ScaleGizmo</code>, <code>snapValue</code>, <code>ViewportInteractionMode</code>"],
                     ["<code>AssetRegistry</code> &amp; <code>PathResolver</code>", "<code>resolveInProject</code>, <code>isInsideDirectory</code>, <code>scanDirectory</code>, <code>save</code>, <code>load</code>, <code>findByGuid</code>, <code>findByRelativePath</code>"],
                     ["<code>AssetManager</code>", "<code>importProjectAssets</code>, <code>reimportAsset</code>, <code>reimportAllChanged</code>, <code>loadObjMesh</code>, <code>loadTexture</code>, <code>removeTexture</code>, <code>getTextureCacheVersion</code>"],
                     ["<code>PhysicsWorld</code>", "<code>fixedUpdate</code>, <code>step</code>, <code>raycast</code>, <code>overlapSphere</code>, <code>setBroadphaseCellSize</code>, <code>getLastStats</code>"],
                     ["<code>AudioEngine</code>", "<code>initialize</code>, <code>loadWavFile</code>, <code>registerTone</code>, <code>playClip</code>, <code>setChannelVolume</code>, <code>setChannelMuted</code>"],
                     ["<code>ScriptEngine</code> &amp; <code>ScriptCompiler</code>", "<code>initialize</code>, <code>loadAssembly</code>, <code>reloadAssembly</code>, <code>compileScripts</code>, <code>findCSharpCompiler</code>, <code>generateCsProj</code>"],
                     ["<code>ProjectManager</code> &amp; <code>BuildPipeline</code>", "<code>createProject</code>, <code>load</code>, <code>save</code>, <code>resolveBinaryDirForProfile</code>, <code>validateProject</code>, <code>exportStandaloneGame</code>"],
                 ],
                 [0.32, 0.68]),
            ],
        },
        {
            "num": 33,
            "key": "ch33",
            "title": "Frequently Asked Questions",
            "blocks": [
                ("h3", "Is Horizon Engine really free?"),
                ("p", "Yes. It is released under the permissive <b>MIT License</b> (<code>LICENSE</code>). You can use, study, modify, and ship commercial or personal games without fees or royalties."),
                ("h3", "Do I need Visual Studio or the .NET SDK to run Horizon Studio?"),
                ("p", "No. Running Horizon Studio or playing exported games only requires the <b>.NET 8.0 (x64) Runtime</b> (or newer major version like .NET 9/10). You only need Roslyn <code>csc.exe</code> (VS Build Tools) or the .NET SDK if you compile new C# scripts or build the engine from C++ source."),
                ("h3", "Will Horizon run on an integrated Intel GPU?"),
                ("p", "Yes. OpenGL 3.3 Core is specifically targeted for integrated hardware. Use the <code>Low</code> preset for fastest performance or <code>Medium</code> for PBR + 1K shadows."),
                ("h3", "Which asset formats are supported?"),
                ("p", "Supported formats in v0.39.2 are <code>.obj</code>, <code>.gltf</code>, and <code>.glb</code> models; <code>.png</code>, <code>.jpg</code>/<code>.jpeg</code>, <code>.bmp</code>, <code>.tga</code>, and <code>.ppm</code> textures; <code>.hmat</code> reusable PBR materials; PCM <code>.wav</code>; and Win32 Media Foundation audio (<code>.mp3</code>, <code>.m4a</code>, <code>.aac</code>, <code>.wma</code>, <code>.flac</code>). <code>.fbx</code> and <code>.ogg</code> are not yet implemented, and <code>AnimationSystem</code> CPU skinning is not yet wired into Editor UI/main <code>Renderer</code>."),
                ("h3", "Can I open old v0.30 projects?"),
                ("p", "Yes. <code>HORIZON_PROJECT 1</code> and <code>HORIZON_SCENE 1/2</code> files stay compatible. Opening a v0.30 project automatically scans <code>assets/</code>, creates <code>asset_registry.hreg</code>, and migrates in-project absolute paths to relative paths."),
                ("h3", "Where are my projects stored when I uninstall?"),
                ("p", "Keep projects outside <code>C:\\Program Files\\Horizon Engine</code> (for example, <code>Documents\\Horizon Projects</code>). The uninstaller never deletes user projects."),
            ],
        },
        {
            "num": 34,
            "key": "ch34",
            "title": "Contributing to Horizon Engine",
            "blocks": [
                ("lead", "Contributions, bug reports, tests, and documentation improvements are welcome inside the development workflow."),
                ("h2", "34.1 Building from Source (Windows x64 + MSVC)"),
                ("code", "powershell",
                 "# Release build\n"
                 "cmake -S . -B build/release -G \"NMake Makefiles\" -DCMAKE_BUILD_TYPE=Release\n"
                 "cmake --build build/release\n"
                 "ctest --test-dir build/release --output-on-failure\n\n"
                 "# Development (Debug) build\n"
                 "cmake -S . -B build/development -G \"NMake Makefiles\" -DCMAKE_BUILD_TYPE=Debug\n"
                 "cmake --build build/development\n"
                 "ctest --test-dir build/development --output-on-failure",
                 "Verified CMake build & test commands (run inside x64 Native Tools prompt)"),
                ("h2", "34.2 Engineering &amp; PR Standards"),
                ("ul", [
                    "Maintain clean <b>C++20</b> compiling with zero warnings under MSVC <code>/W4</code>.",
                    "Preserve OpenGL 3.3 Core compatibility and integrated-GPU performance.",
                    "Preserve C-ABI v4 compatibility and <code>HORIZON_SCENE 1/2</code> backwards compatibility.",
                    "Add headless CTest regression coverage for bug fixes and new systems (note: <code>ScriptingTest</code> automatically skips cleanly when Roslyn/.NET prerequisites are absent).",
                    "Regenerate this handbook via <code>py documentation/build_handbook.py</code> when changing APIs or workflows.",
                ]),
            ],
        },
        {
            "num": 35,
            "key": "ch35",
            "title": "Credits, License and Links",
            "blocks": [
                ("h2", "35.1 Official Links (Verified from Repository)"),
                ("ul", [
                    "<b>Development Repository:</b> <a href=\"https://github.com/AdityaBisht-Coder/Horizon-development\" color=\"#9A7635\">https://github.com/AdityaBisht-Coder/Horizon-development</a>",
                    "<b>Microsoft .NET 8.0 Runtime Download:</b> <a href=\"https://dotnet.microsoft.com/en-us/download/dotnet/8.0\" color=\"#9A7635\">https://dotnet.microsoft.com/en-us/download/dotnet/8.0</a>",
                    "<b>Inno Setup Official Site:</b> <a href=\"https://www.innosetup.com\" color=\"#9A7635\">https://www.innosetup.com</a>",
                ]),
                ("h2", "35.2 Third-Party Open-Source Technologies"),
                ("table",
                 ["Library / Tool", "Role in Horizon Engine"],
                 [
                     ["<b>GLFW 3.4</b>", "Cross-platform window creation, OpenGL context, keyboard/mouse/drop input"],
                     ["<b>GLAD</b>", "OpenGL 3.3 Core function loader (bundled in <code>external/glad/</code>)"],
                     ["<b>Dear ImGui v1.91.9b</b>", "Immediate-mode GUI powering Horizon Studio editor panels"],
                     ["<b>stb_image.h</b>", "Single-header PNG &amp; JPEG decoder (MIT OR Unlicense, Sean Barrett)"],
                     ["<b>cgltf.h</b>", "Single-header glTF 2.0 &amp; GLB loader (MIT License, Johannes Kuhlmann)"],
                     ["<b>Jolt Physics v5.7.0</b>", "Rigid-body, collision mesh, raycast, and wheeled vehicle physics backend (MIT License; <code>HORIZON_ENABLE_JOLT=ON</code> by default)"],
                     ["<b>Windows Media Foundation</b>", "OS-provided Win32 decoder for <code>.mp3</code>, <code>.m4a</code>, <code>.aac</code>, <code>.wma</code>, and <code>.flac</code> (not bundled)"],
                     ["<b>.NET CoreCLR (<code>hostfxr</code>)</b>", "Dynamic managed runtime hosting C# gameplay scripts (C-ABI v4)"],
                     ["<b>Roslyn C# Compiler</b>", "Compiles <code>Horizon.Core.dll</code>, <code>Horizon.Runtime.dll</code>, and user scripts"],
                     ["<b>Inno Setup 6</b>", "Builds <code>HorizonEngine-0.39.2-Setup.exe</code> Windows installer"],
                     ["<b>ReportLab &amp; PyMuPDF</b>", "Generates and verifies this Official PDF Handbook"],
                 ],
                 [0.30, 0.70]),
                ("h2", "35.3 License (MIT License)"),
                ("code", "text",
                 "MIT License\n"
                 "Copyright (c) 2026 Horizon Engine contributors\n\n"
                 "Permission is hereby granted, free of charge, to any person obtaining a copy\n"
                 "of this software and associated documentation files (the \"Software\"), to deal\n"
                 "in the Software without restriction, including without limitation the rights\n"
                 "to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\n"
                 "copies of the Software, and to permit persons to whom the Software is\n"
                 "furnished to do so, subject to the following conditions:\n\n"
                 "The above copyright notice and this permission notice shall be included in all\n"
                 "copies or substantial portions of the Software.\n\n"
                 "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\n"
                 "IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\n"
                 "FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.",
                 "LICENSE — active license of Horizon Engine v0.39.2"),
                ("p", "<i>Thank you for building with Horizon Engine. Keep it lightweight, keep it open, and have fun shipping your game.</i>"),
            ],
        },
    ],
}
