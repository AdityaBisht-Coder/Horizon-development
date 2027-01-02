"""Part IV — C# Scripting, Vehicles, WorldGen & VFX (Chapters 11–14)."""

PART = {
    "key": "part4",
    "part_num": "Part IV",
    "title": "Scripting, Vehicles, Worlds & VFX",
    "subtitle": ".NET 8+ CoreCLR ABI v4, reusable vehicle modules, procedural streaming, and VFX",
    "intro": (
        "Part IV covers gameplay scripting over Horizon Engine's stable C-ABI v4 alongside the "
        "engine's reusable automotive, procedural world-generation, and physics-driven VFX modules."
    ),
    "chapters": [
        {
            "num": 11,
            "key": "ch11",
            "title": "C# Scripting & Native ABI v4",
            "blocks": [
                ("lead", "Horizon Engine embeds the real <b>.NET 8+ CoreCLR</b> runtime dynamically via <code>hostfxr</code>. Native C++20 subsystems stay insulated behind a versioned C-ABI table (<code>HorizonNativeApi</code>, <b><code>kScriptingAbiVersion = 4</code></b>) with compile-time <code>static_assert</code> struct-layout guards inside <code>ScriptInterop.hpp</code>."),
                ("diagram", "scripting_abi"),
                ("h2", "11.1 Compiler Discovery Order & Limitation"),
                ("ol", [
                    "Explicit user-configured path (<code>ScriptCompiler::setConfiguredCompilerPath</code>).",
                    "Environment variables: <code>HORIZON_CSC</code>, then <code>CSC</code>.",
                    "Visual Studio Build Tools / Community / Professional / Enterprise Roslyn <code>csc.exe</code> on Windows.",
                    "Fallback scan of <code>C:/Program Files/dotnet/sdk/*/Roslyn/bincore/csc.dll</code>.",
                ]),
                ("callout", "LIMITATION",
                 "<code>ScriptCompiler::compileScripts()</code> invokes the discovered path directly (<code>\"&lt;csc&gt;\" @\"&lt;rsp&gt;\"</code>). "
                 "If Windows discovery falls through to step 4 (<code>csc.dll</code>), set <code>HORIZON_CSC</code> to a Roslyn <code>csc.exe</code> "
                 "or build your script assembly externally with <code>dotnet build</code>. Horizon Studio has no embedded breakpoint debugger — compile with <code>/debug:portable</code> PDBs and attach VS Code, Visual Studio, or Rider."),
                ("h2", "11.2 <code>Horizon.Core</code> API Surface (27 Public Types)"),
                ("table",
                 ["Source File", "Public Types & Key Members"],
                 [
                     ["<code>Types.cs</code>", "<code>Vec3</code> (math, operators, <code>Lerp</code>), <code>SerializeFieldAttribute</code>, <code>KeyCode</code>"],
                     ["<code>EngineApi.cs</code> (Core)", "<code>Entity</code>, <code>GameBehaviour</code>, <code>Transform</code>, <code>Material</code> (<code>Metallic/Roughness</code>), <code>PhysicsBody</code>, <code>HitResult</code>, <code>AudioChannel</code>, <code>CameraProjectionMode</code>"],
                     ["<code>EngineApi.cs</code> (Static)", "<code>Input</code> (keys/mouse/axis), <code>Camera</code> (<code>FollowTarget/LookAt</code>), <code>ProceduralAnim</code>, <code>Time</code>, <code>Debug</code>, <code>Audio</code>, <code>Physics.Raycast</code>, <code>Scene</code>"],
                     ["<code>EngineApi.cs</code> (ABI v4)", "<code>Vehicle</code> (<code>Create/Destroy/SetInputs/Reset/GetTelemetry/SetGear/Step</code>), <code>VehicleTelemetryData</code>, <code>WheelTelemetryData</code>"],
                     ["<code>VehicleAnimation.cs</code>", "<code>VehicleIndicatorMode</code>, <code>VehiclePartMotion</code>, <code>VehiclePartRig</code>, <code>VehicleVisualController</code>"],
                 ],
                 [0.26, 0.74]),
                ("h2", "11.3 Lifecycle & Example Script"),
                ("p", "Subclass <code>GameBehaviour</code> and override <code>Awake()</code>, <code>Start()</code>, <code>Update(float dt)</code>, <code>FixedUpdate(float fixedDt)</code>, <code>OnCollisionEnter(Entity)</code>, <code>OnTriggerEnter(Entity)</code>, and <code>OnDestroy()</code> (guaranteed to run at most once). Exceptions inside managed callbacks are caught and logged without crashing the native engine."),
                ("code", "csharp",
                 "using Horizon.Core;\n"
                 "\n"
                 "namespace SkyCollectorCS\n"
                 "{\n"
                 "    public class CoinSpinner : GameBehaviour\n"
                 "    {\n"
                 "        [SerializeField] public float SpinSpeed = 115.0f;\n"
                 "        [SerializeField] public int ScoreValue = 100;\n"
                 "\n"
                 "        public override void Update(float deltaTime)\n"
                 "        {\n"
                 "            Transform.Rotate(new Vec3(0f, SpinSpeed * deltaTime, 0f));\n"
                 "        }\n"
                 "    }\n"
                 "}",
                 "examples/SkyCollectorCS/CoinSpinner.cs (Excerpt)"),
                ("h2", "11.4 Hot-Reload & Validate-Before-Unload"),
                ("p", "User script DLLs load from memory (<code>MemoryStream</code>) inside a collectible <code>AssemblyLoadContext</code> so files on disk are never locked. During reload, the candidate assembly is loaded and validated <b>before</b> unloading the previous context — failed reloads keep existing scripts running intact while preserving Inspector <code>[SerializeField]</code> values."),
            ],
        },
        {
            "num": 12,
            "key": "ch12",
            "title": "Vehicle Systems Architecture",
            "blocks": [
                ("lead", "Horizon Engine ships a reusable, vehicle-independent suite of automotive C++ libraries and C# ABI v4 bindings. It is <b>not</b> hardcoded around any specific commercial vehicle — any properly structured GLB rig can bind to it. No proprietary vehicle models or recordings are distributed with the engine."),
                ("h2", "12.1 Reusable Subsystem Inventory"),
                ("table",
                 ["Layer", "Repository Headers / Files", "Capabilities"],
                 [
                     ["Built-in Vehicle Physics", "<code>include/horizon/Physics/VehiclePhysics/</code> (7 headers)", "120 Hz fixed-timestep 6-DOF sim, spring-damper suspension, anti-roll bars, simplified Pacejka Magic Formula tire, torque curve, FWD/RWD/AWD, auto/manual shifting."],
                     ["Jolt Vehicle Backend", "<code>src/Physics/Jolt/JoltVehicle.cpp</code>", "Dispatched via <code>--physics jolt</code> using Jolt <code>VehicleConstraint</code> &amp; <code>WheeledVehicleController</code> with multi-surface friction."],
                     ["C# ABI v4 Interface", "<code>ScriptInterop.hpp</code>, <code>managed/Horizon.Core/EngineApi.cs</code>", "Safe <code>Vehicle</code> static class + <code>VehicleTelemetryData</code> &amp; 4× <code>WheelTelemetryData</code> PODs."],
                     ["Animation &amp; Lighting", "<code>Animation/{VehicleAnimation,VehicleLighting}.hpp</code>", "Node rigs for steering, wheels, suspension, doors/bonnet/boot, needles; manual/auto headlights, high beam, brake, reverse, indicators, hazards."],
                     ["Vehicle Audio", "<code>Audio/VehicleAudio.hpp</code>", "Telemetry-driven RPM/throttle/skid/wind/brake controller targeting <code>IAudioBackend</code>."],
                     ["Camera, VFX &amp; HUD", "<code>Camera/VehicleCameraController.hpp</code>, <code>VFX/</code>, <code>UI/VehicleHUD.hpp</code>", "Chase/Free/Interior cameras, physics-driven smoke/skids/dust/brake-glow/exhaust, classic analog gauges."],
                 ],
                 [0.21, 0.34, 0.45]),
                ("callout", "STATUS",
                 "All vehicle subsystems are <b>Implemented as reusable C++ libraries &amp; C# ABI v4</b> and verified by 11 dedicated CTest suites "
                 "(<code>VehiclePhysicsV390Test</code>, <code>JoltPhysicsTest</code>, <code>JoltRuntimeTest</code>, <code>JoltTractionTest</code>, "
                 "<code>JoltSuspensionDynamicsTest</code>, <code>VehicleAnimationTest</code>, <code>VehicleLightingTest</code>, <code>VehicleAudioTest</code>, "
                 "<code>VehicleVfxTest</code>, <code>VehicleHudTest</code>, <code>Phase11AudioAndPhysicsTest</code>)."),
                ("h2", "12.2 Zero-Leak Telemetry Flow"),
                ("p", "Gameplay and visual scripts never compute physics directly. Whether <code>--physics horizon</code> or <code>--physics jolt</code> runs underneath, telemetry flows identically: <b>Physics Step → <code>ScriptVehicleTelemetry</code> POD → <code>Vehicle.GetTelemetry()</code> → <code>VehicleVisualController</code> / Lighting / Audio / VFX / HUD</b>."),
            ],
        },
        {
            "num": 13,
            "key": "ch13",
            "title": "Procedural World Generation",
            "blocks": [
                ("lead", "Horizon Engine includes a deterministic, chunk-streamed procedural world-generation library under <code>include/horizon/WorldGen/</code> (11 headers). Given the same world seed and <code>ChunkCoord</code>, it produces identical terrain heights, biome classification, road geometry, and prop placements."),
                ("diagram", "worldgen_pipeline"),
                ("callout", "STATUS",
                 "<b>Library / C++ Only:</b> Compiled into the core engine and verified by <code>ProceduralWorldTest</code> and <code>MapRegistryAndCityTest</code>. "
                 "There is currently <b>no</b> dedicated procedural-world authoring tab inside Horizon Studio Editor."),
                ("h2", "13.1 Module Inventory (<code>include/horizon/WorldGen/</code>)"),
                ("table",
                 ["Header", "Core Types", "Role"],
                 [
                     ["<code>WorldGenConfig.hpp</code>", "<code>BiomeType</code>, <code>RoadType</code>, <code>BiomeAtmosphere</code>, <code>ChunkCoord</code>, <code>DeterministicRng</code>", "Seeding, biome/road enums, atmosphere profiles"],
                     ["<code>NoiseAndBiomes.hpp</code>", "<code>NoiseField</code>", "Multi-octave height &amp; biome sampling"],
                     ["<code>RoadNetwork.hpp</code>", "<code>RoadNetwork</code>, <code>LoopSample</code>", "Connected procedural road graph &amp; clearance"],
                     ["<code>ChunkGenerator.hpp</code>", "<code>ChunkGenerator</code>, <code>ChunkData</code>, <code>PropInstanceData</code>", "Builds terrain meshes, roads &amp; prop transforms"],
                     ["<code>ProceduralWorldManager.hpp</code>", "<code>ProceduralWorldManager</code>, <code>LoadedChunk</code>, <code>WorldStreamingStats</code>", "Streams/unloads chunks, Jolt colliders &amp; instancing"],
                     ["<code>MapRegistry.hpp</code>", "<code>MapRegistry</code>, <code>MapDefinition</code>, <code>MapCategory</code>", "Discovers playable maps from config directories"],
                     ["<code>CityMapLoader.hpp</code>", "<code>CityMapLoader</code>, <code>CityMapStats</code>", "Loads static city meshes &amp; collision parity"],
                     ["<code>CityAndHorizon</code> / <code>Scenery*</code> / <code>WorldRegions</code>", "<code>Tile</code>, <code>City</code>, <code>Kind</code>, <code>Builder</code>, <code>Split</code>", "Regional layout &amp; procedural scenery builders"],
                 ],
                 [0.29, 0.35, 0.36]),
                ("h2", "13.2 Memory Hygiene & Engine Reuse"),
                ("p", "Unloading chunks or switching maps cleanly removes instanced groups, GPU resources, and Jolt static collision bodies without leaking object or texture counts. Streamed vegetation reuses the core renderer's v0.38.0 <code>InstancedGroup</code>, <code>LODGroup</code>, and Gribb–Hartmann <code>Frustum</code> culling."),
            ],
        },
        {
            "num": 14,
            "key": "ch14",
            "title": "VFX & Environment Systems",
            "blocks": [
                ("lead", "Horizon Engine combines core OpenGL 3.3 environment systems (<code>include/horizon/Renderer/EnvironmentSystems.hpp</code>) with reusable physics-driven vehicle VFX (<code>include/horizon/Vfx/VehicleVFX.hpp</code> and <code>VehicleVfxRenderer.hpp</code>)."),
                ("h2", "14.1 Core Environment Systems (Implemented)"),
                ("ul", [
                    "<b>Atmospheric Fog (<code>FogSettings</code>):</b> Supports <code>None</code>, <code>Linear</code>, <code>Exp</code>, and <code>Exp2</code> distance attenuation, exponential height falloff, and sun/horizon color blending.",
                    "<b>Frustum Culling (<code>Frustum</code>):</b> Extracts 6 view-projection planes (Gribb–Hartmann) and tests oriented bounding boxes (Arvo algorithm) before issuing draw calls.",
                    "<b>Multi-Level LOD (<code>LODGroup</code> / <code>LODLevel</code>):</b> Up to 4 levels (<code>kMaxLodLevels = 4</code>) with transition hysteresis, <code>lodBias</code>, and per-level material overrides.",
                    "<b>GPU Instancing (<code>InstancedGroup</code>):</b> Draws large vegetation or prop batches with per-instance transforms and RGB tints, including alpha-cutout shadow support.",
                ]),
                ("h2", "14.2 Physics-Driven Vehicle VFX (C++ Library)"),
                ("p", "<code>VehicleVFX.hpp</code> and <code>VehicleVfxRenderer.hpp</code> drive lightweight visual effects directly from real wheel telemetry and <code>SurfaceMaterialType</code> rather than decorative timers:"),
                ("ul", [
                    "Tire smoke scaled by slip ratio, slip angle, and normal load.",
                    "Surface-dependent dust and particulate plumes (asphalt, gravel, grass, dirt).",
                    "Persistent ground skid-mark ribbons aligned to contact normals.",
                    "Brake-glow and exhaust visual cues synchronized to braking heat and engine state.",
                ]),
                ("callout", "NOTE",
                 "Core <code>Renderer.cpp</code> remains a lean forward OpenGL 3.3 pipeline. Experimental standalone deferred rendering experiments outside the core engine are intentionally kept separate and are not part of the public Horizon Studio renderer."),
            ],
        },
    ],
}
