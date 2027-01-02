"""Part V — Profiling, Testing, Deployment & Reference (Chapters 15–17)."""

PART = {
    "key": "part5",
    "part_num": "Part V",
    "title": "Profiling, Deployment & Reference",
    "subtitle": "Async GPU timers, benchmarks, 39 CTest suites, installers, troubleshooting & licenses",
    "intro": (
        "Part V equips developers and contributors to measure real CPU/GPU performance, execute "
        "automated regression tests, package clean MIT-licensed public releases, and diagnose "
        "common runtime or build issues quickly."
    ),
    "chapters": [
        {
            "num": 15,
            "key": "ch15",
            "title": "Profiling & Benchmarking",
            "blocks": [
                ("lead", "Horizon Engine pairs a real-time <b>Profiler</b> tab inside Horizon Studio with non-blocking OpenGL GPU timers (<code>GpuTimerRing</code>) and reproducible command-line benchmarks (<code>--run-benchmarks</code>)."),
                ("figure", "profiler_v0370.png",
                 "Figure 15.1 — Real Horizon Studio 2×2 Profiler &amp; Benchmark dashboard (public v0.37.0 capture on Intel Arc 130T, outer OS edges cropped in memory): live FPS (120.0), CPU frame (8.63 ms), async GPU pass times (Shad 0.07 ms / Main 0.37 ms), RAM working set, skipped binds, and Run Benchmark selector.",
                 205,
                 (10, 0, 10, 16)),
                ("h2", "15.1 Profiler Metrics (<code>include/horizon/Core/Profiler.hpp</code>)"),
                ("ul", [
                    "<b>History buffer:</b> Rolling window supporting <code>60</code>, <code>180</code>, or <code>360</code> frames (<code>kMaxHistoryCapacity = 360</code>).",
                    "<b>Async GPU timing (<code>GpuTimerRing</code>):</b> Ring capacity <code>kRingSize = 4</code> measuring <code>GpuPass::Shadow</code> and <code>GpuPass::Main</code> with non-nested <code>GL_TIME_ELAPSED</code> queries polled via <code>GL_QUERY_RESULT_AVAILABLE</code> (never stalls the GPU).",
                    "<b>Render stats (<code>RenderStats</code>):</b> <code>cpuSubmitMs</code>, <code>gpuShadowMs</code>, <code>gpuMainMs</code>, <code>gpuFrameMs</code>, <code>culledObjects</code>, <code>instancedDrawCalls</code>, <code>lodCounts[4]</code>, <code>redundantTexBindsSkipped</code>, <code>redundantVaoBindsSkipped</code>, and <code>droppedPointLights</code>.",
                    "<b>Physics stats (<code>PhysicsStats</code>):</b> <code>totalBodies</code>, <code>broadphaseCandidatePairs</code> vs. <code>allPairsBaseline</code>, <code>narrowphaseTests</code>, <code>collisionsDetected</code>, and <code>stepTimeMs</code>.",
                ]),
                ("h2", "15.2 Automated CLI Benchmarks (<code>Benchmark.hpp</code>)"),
                ("p", "Horizon provides five built-in benchmark scenarios: <code>Empty</code>, <code>Locomotive55Mesh</code>, <code>LargeObjectCount</code>, <code>TextureHeavy</code>, and <code>MaterialHeavy</code>. Run them headlessly/automatically and export CSV + JSON reports:"),
                ("code", "powershell",
                 ".\\build\\release\\Horizon.exe --run-benchmarks out\\benchmarks\\local_baseline",
                 "Exporting Benchmark Reports"),
            ],
        },
        {
            "num": 16,
            "key": "ch16",
            "title": "Testing, Packaging & Deployment",
            "blocks": [
                ("h2", "16.1 Running the 39 CTest Suites"),
                ("p", "<code>CMakeLists.txt</code> registers <b>39 CTest suites</b> across core, editor, assets, rendering, physics, Jolt, vehicles, audio, scripting, and procedural world generation. Always build the <b>full</b> build directory before executing <code>ctest</code> (building only <code>--target Horizon</code> leaves test binaries unbuilt and reported as <code>Not Run</code>):"),
                ("code", "powershell",
                 "cmake --build build/release --config Release\n"
                 "ctest --test-dir build/release --output-on-failure\n"
                 "\n"
                 "# Subset example: run only Jolt-related suites\n"
                 "ctest --test-dir build/release -R \"Jolt\" --output-on-failure",
                 "Building & Executing All Tests"),
                ("table",
                 ["Domain", "Count", "Registered Test Suites"],
                 [
                     ["Core / Editor / Project", "12", "<code>MathTest</code>, <code>CameraTest</code>, <code>ProfilerTest</code>, <code>ProfilerAdvancedTest</code>, <code>StabilityV37Test</code>, <code>ProjectOpenHotfixTest</code>, <code>SceneSerializerTest</code>, <code>SceneStorageTest</code>, <code>EditorStabilityTest</code>, <code>EditorRefinementTest</code>, <code>WorldAndGameTest</code>, <code>ProjectAndSystemsTest</code>"],
                     ["Assets / Rendering / VP", "7", "<code>AssetsTest</code>, <code>AssetPipelineTest</code>, <code>MaterialAssetTest</code>, <code>GltfV372Test</code>, <code>RenderingV380Test</code>, <code>EnvV375Test</code>, <code>ViewportInteractionTest</code>"],
                     ["Animation &amp; Camera", "2", "<code>AnimationAndCameraV373Test</code>, <code>Phase6CameraAndV05Test</code>"],
                     ["Physics / Jolt / Vehicle", "10", "<code>PhysicsTest</code>, <code>VehiclePhysicsV390Test</code>, <code>JoltPhysicsTest</code>, <code>JoltRuntimeTest</code>, <code>JoltTractionTest</code>, <code>JoltSuspensionDynamicsTest</code>, <code>VehicleAnimationTest</code>, <code>VehicleLightingTest</code>, <code>VehicleVfxTest</code>, <code>VehicleHudTest</code>"],
                     ["Audio &amp; FMOD", "5", "<code>AudioTest</code>, <code>AudioAndMemoryV374Test</code>, <code>VehicleAudioTest</code>, <code>Phase11AudioAndPhysicsTest</code>, <code>HybridAudioBackendTest</code>"],
                     ["Scripting &amp; WorldGen", "3", "<code>ScriptingTest</code>, <code>ProceduralWorldTest</code>, <code>MapRegistryAndCityTest</code>"],
                 ],
                 [0.24, 0.08, 0.68]),
                ("h2", "16.2 Atomic Standalone Game Export (<code>BuildPipeline</code>)"),
                ("diagram", "export_pipeline"),
                ("p", "From the Editor's <b>Build &amp; Export</b> tab, Horizon validates the engine executable, startup scene, configured <code>SCRIPT_ASSEMBLY</code>, and <code>managed/</code> runtime files, copies everything recursively into a temporary <code>.staging-*</code> directory, writes <code>export_manifest.txt</code> and a space-safe <code>RunGame.bat</code>, and promotes atomically only when zero errors occur."),
                ("h2", "16.3 Public Distribution & Windows Installer"),
                ("code", "powershell",
                 "# 1. Stage distribution (pass explicit v0.39.2 path)\n"
                 "powershell -ExecutionPolicy Bypass -File scripts/package_game.ps1 -BuildDir build/release_nofmod -OutputDir dist/HorizonEngine-v0.39.2\n"
                 "# Copy THIRD_PARTY_NOTICES.md and ATTRIBUTIONS.md into dist/HorizonEngine-v0.39.2/ if missing\n"
                 "\n"
                 "# 2. Compile Inno Setup 6 installer (prints byte size & SHA-256)\n"
                 "powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1 -Version 0.39.2 -OverwriteExisting",
                 "Public Packaging & Installer Build"),
                ("callout", "WARNING",
                 "<b>Known Packaging Script Gaps:</b> <code>scripts/package_game.ps1</code> still defaults to <code>v0.34.2</code>, copies <code>docs/*.md</code> non-recursively, and omits <code>THIRD_PARTY_NOTICES.md</code> / <code>ATTRIBUTIONS.md</code>. "
                 "<code>tools/generate_installer_assets.ps1</code> defaults to <code>-Version 0.32.0</code> — pass <code>-Version 0.39.2</code> explicitly."),
            ],
        },
        {
            "num": 17,
            "key": "ch17",
            "title": "Reference, Troubleshooting & Licensing",
            "blocks": [
                ("h2", "17.1 Exact CLI Reference (<code>src/main.cpp</code>)"),
                ("table",
                 ["Flag", "Arguments", "Default / Behavior"],
                 [
                     ["<code>--game</code>", "<code>&lt;path.hproj&gt;</code>", "Launches standalone game mode (no editor chrome)"],
                     ["<code>--project</code>", "<code>&lt;path.hproj&gt;</code>", "Opens project inside Horizon Studio Editor"],
                     ["<code>--scene</code>", "<code>&lt;path.hscene&gt;</code>", "Loads specified scene file directly"],
                     ["<code>--run-benchmarks</code>", "<code>&lt;outDir&gt;</code>", "Runs all 5 benchmark scenarios &amp; writes CSV/JSON"],
                     ["<code>--physics</code>", "<code>horizon | jolt</code>", "Selects physics backend (runtime default: <code>horizon</code>; invalid value exits <code>1</code>)"],
                     ["<code>--version</code>", "<i>(none)</i>", "Prints <code>Horizon Engine 0.39.2</code> and exits <code>0</code>"],
                 ],
                 [0.24, 0.22, 0.54]),
                ("h2", "17.2 Version & Format Contract Reference"),
                ("table",
                 ["Constant", "Value", "Source Header"],
                 [
                     ["<code>kVersionString</code>", "<code>\"0.39.2\"</code>", "<code>include/horizon/Core/Version.hpp</code>"],
                     ["<code>kSceneFormatVersion</code>", "<code>2</code> (reads <code>1</code> &amp; <code>2</code>)", "<code>include/horizon/Core/Version.hpp</code>"],
                     ["<code>kScriptingAbiVersion</code>", "<code>4</code>", "<code>include/horizon/Core/Version.hpp</code>"],
                     ["<code>kAssetRegistryFormatVersion</code>", "<code>2</code> (reads <code>1</code> &amp; <code>2</code>)", "<code>include/horizon/Assets/AssetRegistry.hpp</code>"],
                     ["<code>kMaterialAssetFormatVersion</code>", "<code>1</code> (<code>.hmat</code>)", "<code>include/horizon/Scene/MaterialAsset.hpp</code>"],
                 ],
                 [0.34, 0.26, 0.40]),
                ("h2", "17.3 Common Troubleshooting"),
                ("table",
                 ["Symptom", "Cause & Verified Fix"],
                 [
                     ["Missing .NET runtime on launch", "Install <b>x64 .NET 8.0+ Runtime</b> (<code>Microsoft.NETCore.App &gt;= 8</code> + <code>hostfxr.dll</code>). Verify with <code>dotnet --list-runtimes</code>."],
                     ["Bare <code>Horizon.exe Game.hproj</code> ignored", "Use <code>--game Game.hproj</code> or <code>--project Game.hproj</code>."],
                     ["C# compile fails / hits <code>csc.dll</code>", "Install Visual Studio Build Tools (Roslyn <code>csc.exe</code>), set <code>HORIZON_CSC</code>, or build with <code>dotnet build</code>."],
                     ["Shortcuts stop responding", "ImGui text input holds focus; click back inside the Scene Viewport."],
                     ["Point lights seem missing", "Check <code>RenderStats::droppedPointLights</code> in Profiler (caps: 4 Medium / 8 High)."],
                     ["Rotated Box acts as AABB", "Built-in backend uses AABBs; launch with <code>--physics jolt</code>."],
                     ["<code>.ogg</code> audio fails to load", "Convert to <code>.wav</code> (portable) or <code>.flac/.m4a/.mp3</code> (Win32 Media Foundation)."],
                     ["CTest shows 37/39 <code>Not Run</code>", "Build all targets (<code>cmake --build build/release</code>), not only <code>--target Horizon</code>."],
                 ],
                 [0.34, 0.66]),
                ("h2", "17.4 Licensing, Governance & Third-Party Notices"),
                ("ul", [
                    "<b>Horizon Engine &amp; Studio:</b> MIT License (<code>LICENSE</code>).",
                    "<b>Third-party dependencies:</b> GLFW 3.4, GLAD, Dear ImGui v1.91.9b, <code>cgltf</code>, <code>stb_image</code>, <code>stb_image_write</code>, Jolt Physics v5.7.0 (MIT) — see <code>THIRD_PARTY_NOTICES.md</code> and <code>ATTRIBUTIONS.md</code>.",
                    "<b>Proprietary exclusions:</b> FMOD Studio SDK/binaries are <i>not</i> bundled (<code>HORIZON_ENABLE_FMOD=OFF</code>). Commercial games (e.g., Horizon Drive) are separate and never distributed under the engine's MIT license.",
                    "<b>Governance:</b> See <code>CONTRIBUTING.md</code>, <code>SECURITY.md</code>, and <code>CODE_OF_CONDUCT.md</code>.",
                ]),
                ("h2", "17.5 Next Edition Scope"),
                ("p", "Automated API reference generation (Doxygen for C++20 headers and XML documentation comments for <code>Horizon.Core</code>) is intentionally deferred to <b>Phase 4</b> and is not part of Handbook 2.0."),
            ],
        },
    ],
}
