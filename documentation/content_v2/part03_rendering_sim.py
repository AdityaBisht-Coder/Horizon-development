"""Part III — Rendering, Physics, Audio & Animation (Chapters 7–10)."""

PART = {
    "key": "part3",
    "part_num": "Part III",
    "title": "Rendering, Physics, Audio & Animation",
    "subtitle": "OpenGL 3.3 Core PBR, Jolt v5.7.0, hybrid audio backends, and animation status",
    "intro": (
        "Part III documents the simulation and presentation subsystems that power Horizon Engine "
        "v0.39.2. Every implemented capability is separated clearly from optional local SDKs "
        "and C++-only library modules not yet wired into the Editor UI."
    ),
    "chapters": [
        {
            "num": 7,
            "key": "ch07",
            "title": "Rendering Architecture (OpenGL 3.3 Core)",
            "blocks": [
                ("lead", "Horizon Engine's core renderer is a forward <b>OpenGL 3.3 Core</b> Cook-Torrance GGX PBR pipeline engineered for broad compatibility across integrated and dedicated GPUs. Since v0.38.0 it also includes frustum culling, multi-level LOD groups, GPU instancing, and atmospheric fog."),
                ("diagram", "rendering_pipeline"),
                ("h2", "7.1 Implemented Pipeline Features"),
                ("ul", [
                    "<b>Forward PBR shading:</b> Cook-Torrance GGX NDF, Fresnel-Schlick, Smith geometry term, tangent-free screen-space <code>dFdx/dFdy</code> normal mapping, emissive &amp; occlusion maps (texture units 5 &amp; 6), and <code>KHR_materials_pbrSpecularGlossiness</code> import conversion.",
                    "<b>Directional shadow mapping:</b> Depth-only FBO shadow pass with texel snapping (reduces shimmering), 3×3 PCF soft sampling, and slope-scaled bias.",
                    "<b>Skybox &amp; tone mapping:</b> Procedural sky gradient with sun disc or <code>.hdr</code> equirectangular environment map, Fresnel reflections, ACES filmic tone mapping, and sRGB gamma output.",
                    "<b>Alpha modes &amp; state caching:</b> <code>Opaque</code>, <code>Mask</code> (<code>alphaCutoff</code> including shadow cutouts), and back-to-front sorted <code>Blend</code> transparency, plus <code>doubleSided</code> support and redundant texture/VAO bind skipping tracked in <code>RenderStats</code>.",
                    "<b>Culling, LOD &amp; Instancing (v0.38.0):</b> Gribb–Hartmann 6-plane <code>Frustum</code> culling with Arvo AABB transforms, <code>LODGroup</code> (<code>kMaxLodLevels = 4</code> with hysteresis), <code>InstancedGroup</code> with per-instance transforms &amp; RGB tint, and <code>FogSettings</code> (<code>None/Linear/Exp/Exp2</code> + height falloff).",
                ]),
                ("h2", "7.2 Quality Presets (<code>GraphicsSettings</code>)"),
                ("table",
                 ["Preset", "Lighting / PBR", "Shadow Map", "Point Lights", "Notes"],
                 [
                     ["<b>Very Low</b>", "Unlit / Off", "Off", "0", "<code>renderScale = 0.65</code>, reduced vegetation"],
                     ["<b>Low</b>", "Fast path", "Off", "Minimal", "Designed for low-end integrated GPUs"],
                     ["<b>Medium</b> (default)", "Full PBR", "1024×1024 PCF", "Up to 4", "Balanced default preset"],
                     ["<b>High</b>", "Full PBR", "2048×2048 PCF", "Up to 8", "Enables single-pass Soft Glow"],
                     ["<b>Custom</b>", "User-defined", "User-defined", "Up to 8", "Manual tuning via Graphics &amp; Lighting tab"],
                 ],
                 [0.18, 0.16, 0.18, 0.16, 0.32]),
                ("callout", "LIMITATION",
                 "<b>Core Renderer Boundaries:</b> Active point lights are capped at <b>8</b> (excess enabled lights are reported honestly in <code>RenderStats::droppedPointLights</code>). "
                 "The optional <code>Soft Glow</code> toggle is a <b>single-pass bright-threshold lift</b> — not a multi-pass separable HDR Gaussian bloom pipeline. "
                 "Deferred G-buffer rendering, Cascaded Shadow Maps (CSM), SSAO, SSR, and EBO indexed meshes are <b>not</b> part of the core <code>Renderer.cpp</code> pipeline."),
                ("figure", "editor_v033_capture.png",
                 "Figure 7.2 — Real Horizon Studio PBR lighting scene (public v0.33.0 capture): directional SunLight paired with warm/silver accent lights illuminating metallic brass and dielectric surfaces.",
                 190),
                ("h2", "7.3 GPU Cache & Framebuffer Safety"),
                ("p", "Reimporting a texture increments <code>TextureData::generation</code> so the renderer cleanly re-uploads GPU handles; disk-backed textures release CPU pixels after upload via <code>releaseCpuPixels()</code>. Framebuffers validate dimensions (≤ 8192 px), handle allocation failures, and log incomplete FBO states to the Console."),
            ],
        },
        {
            "num": 8,
            "key": "ch08",
            "title": "Physics & Jolt Integration (v5.7.0)",
            "blocks": [
                ("lead", "Horizon Engine supports <b>two selectable physics backends</b> declared in <code>include/horizon/Physics/PhysicsBackend.hpp</code>: the lightweight built-in <code>PhysicsWorld</code> (runtime default) and <b>Jolt Physics v5.7.0</b> (MIT, compiled ON by default via <code>HORIZON_ENABLE_JOLT=ON</code> and selected via <code>--physics jolt</code>)."),
                ("diagram", "physics_backend"),
                ("h2", "8.1 Comparing Physics Backends"),
                ("table",
                 ["Feature", "Built-in (--physics horizon)", "Jolt v5.7.0 (--physics jolt)"],
                 [
                     ["Compile Flag", "Always compiled", "<code>HORIZON_ENABLE_JOLT=ON</code> (default)"],
                     ["Runtime Default", "<b>Yes</b>", "Opt-in via CLI / launch options"],
                     ["Broadphase", "Uniform spatial-hash grid (default cell <code>4.0</code>)", "Jolt BVH broadphase"],
                     ["Box Colliders", "<b>AABB only</b> (no rotated OBB)", "Full rotated rigid bodies &amp; mesh shapes"],
                     ["Queries", "Exact Box/Sphere/Capsule raycast &amp; overlap", "Jolt raycasts &amp; surface queries"],
                     ["Wheeled Vehicles", "120 Hz custom <code>VehiclePhysics</code>", "<code>VehicleConstraint</code> + <code>WheeledVehicleController</code>"],
                     ["C# Exposure", "POD structs only", "Zero Jolt headers/types leaked to C#"],
                 ],
                 [0.24, 0.37, 0.39]),
                ("h2", "8.2 Built-In Broadphase, Layers & Queries"),
                ("p", "The built-in backend replaces unrestricted all-pairs tests with a deduplicated spatial-hash grid (<code>setBroadphaseCellSize</code>) routing oversized bodies (&gt;64 cells) through a safe fallback list. <code>PhysicsStats</code> reports <code>totalBodies</code>, <code>broadphaseCandidatePairs</code>, <code>allPairsBaseline</code>, <code>narrowphaseTests</code>, <code>collisionsDetected</code>, and <code>stepTimeMs</code> in the Profiler tab. All pairs and queries honor 32-bit <code>layer</code>/<code>mask</code> filtering."),
                ("h2", "8.3 Surface Classification & Backend Dispatch"),
                ("p", "<code>PhysicsBackend.hpp</code> defines <code>SurfaceMaterialType</code> (<code>DryAsphalt</code>, <code>WetAsphalt</code>, <code>Gravel</code>, <code>Grass</code>, <code>Dirt</code>) and <code>classifySurfaceFromName()</code> so traction and audio respond consistently across worlds. <code>ScriptEngine</code> dispatches vehicle creation, stepping, transform sync, reset, and destruction to the selected backend without duplicate simulation or silent fallback."),
                ("callout", "NOTE",
                 "Use <code>--physics jolt</code> whenever you need rotated oriented bounding boxes (OBB), static triangle-mesh collision shapes, or Jolt wheeled-vehicle dynamics."),
            ],
        },
        {
            "num": 9,
            "key": "ch09",
            "title": "Audio Engine & Optional FMOD Studio",
            "blocks": [
                ("lead", "Audio flows through the abstract <code>IAudioBackend</code> interface (<code>include/horizon/Audio/AudioBackend.hpp</code>). The built-in 32-voice software mixer is always available and requires no proprietary SDK; an optional <b>FMOD Studio</b> adapter exists for local builds with a separately licensed SDK."),
                ("diagram", "audio_architecture"),
                ("h2", "9.1 Built-In Audio Engine (<code>AudioEngine</code>)"),
                ("ul", [
                    "<b>Software mixer:</b> 32-voice stereo 44.1 kHz Win32 WaveOut (<code>winmm</code>) mixer supporting looping, pitch resampling (<code>0.1×–4.0×</code>), pause/resume/stop, voice stealing, and <code>tanh</code> soft limiting.",
                    "<b>3D spatialization &amp; channels:</b> Distance attenuation and equal-power stereo panning relative to listener orientation, plus independent <code>SFX</code>, <code>Music</code>, and <code>UI</code> channel volumes/mutes under master volume (default <code>0.7</code>).",
                    "<b>Built-in synthesized clips:</b> <code>\"click\"</code>, <code>\"jump\"</code>, <code>\"coin\"</code>, <code>\"hit\"</code>, <code>\"win\"</code>, and <code>\"lose\"</code> require zero external files.",
                    "<b>Headless mode:</b> <code>AudioEngine::initialize(headless=true)</code> mixes deterministically without opening an OS device (used by CTest).",
                ]),
                ("h2", "9.2 Supported Audio File Formats"),
                ("table",
                 ["Format", "Decoder", "Platform"],
                 [
                     ["<code>.wav</code>", "Built-in PCM WAV parser", "Cross-platform"],
                     ["<code>.mp3</code>, <code>.m4a</code>, <code>.aac</code>, <code>.wma</code>, <code>.flac</code>", "Windows Media Foundation (<code>mfplat</code>, <code>mfreadwrite</code>, <code>mfuuid</code>)", "Windows (Win32) only"],
                     ["<code>.ogg</code>", "<i>Not implemented</i>", "Convert to <code>.wav</code>, <code>.flac</code>, or <code>.m4a</code>"],
                 ],
                 [0.34, 0.44, 0.22]),
                ("h2", "9.3 Optional FMOD Studio Adapter (<code>HORIZON_ENABLE_FMOD</code>)"),
                ("p", "FMOD Studio is proprietary middleware and is <b>never bundled</b> inside this repository or public Windows installers. <code>HORIZON_ENABLE_FMOD</code> defaults to <code>OFF</code>. When built locally with <code>-DHORIZON_ENABLE_FMOD=ON -DHORIZON_FMOD_SDK_ROOT=&lt;path&gt;</code>, <code>FmodAudioBackend</code> implements strict bank loading (<code>allowFallbackToBuiltIn = false</code> by default) and deep <code>AudioEventDiagnostic</code> telemetry reporting real vs. virtual voices, bus gains, and RMS/peak signal audibility."),
                ("callout", "LIMITATION",
                 "Built-in DSP reverb and <code>.ogg</code> decoding are not implemented. Verify FMOD licensing terms directly before redistributing any FMOD-enabled build."),
            ],
        },
        {
            "num": 10,
            "key": "ch10",
            "title": "Animation Systems",
            "blocks": [
                ("lead", "Horizon Engine contains two distinct animation capabilities: a reusable <b>C++ skeletal/keyframe animation library</b> (<code>AnimationSystem.hpp</code>) and a <b>runtime-ready node-based vehicle rig controller</b> (available in both C++ and C# via <code>VehicleVisualController</code>)."),
                ("callout", "STATUS",
                 "<b>Honest Integration Boundary:</b> <code>AnimationSystem</code> (keyframe playback, glTF animation loading, and CPU skinning via <code>SkinData</code>) is <b>Library / C++ Only</b> in v0.39.2 — it is verified by <code>AnimationAndCameraV373Test</code> but is <b>not yet wired into the Horizon Studio Editor UI or the main <code>Renderer</code> draw path</b>."),
                ("h2", "10.1 Core Animation Library (<code>include/horizon/Animation/AnimationSystem.hpp</code>)"),
                ("ul", [
                    "<b>Math &amp; curves:</b> <code>Quat</code> quaternion math, <code>AnimationInterpolation</code> (<code>Step</code>, <code>Linear</code>, <code>CubicSpline</code>), and <code>AnimationPath</code> (<code>Translation</code>, <code>Rotation</code>, <code>Scale</code>).",
                    "<b>Playback:</b> <code>AnimationPlayer</code> evaluates tracks over time and applies TRS updates.",
                    "<b>CPU skinning:</b> <code>SkinData</code>, <code>SkinJoint</code>, and <code>VertexSkinWeight</code> structures compute skinned vertex positions on the CPU.",
                    "<b>Import:</b> <code>GltfAnimationLoader</code> extracts glTF animation clips and skins alongside <code>cgltf</code> geometry.",
                ]),
                ("h2", "10.2 Procedural & Node-Based Animation (Implemented in Runtime)"),
                ("p", "For immediate animated gameplay inside Horizon Studio and C# scripts today, use either:"),
                ("ul", [
                    "<b><code>ProceduralAnim</code> (C# static helper):</b> <code>Lerp</code>, <code>MoveTowards</code>, <code>LerpAngle</code>, and <code>SpinLocal(entity, degreesPerSec, deltaTime)</code>.",
                    "<b><code>VehiclePartRig</code> &amp; <code>VehicleVisualController</code> (C# &amp; C++):</b> Rest-pose-anchored cached node bindings driving steering wheels, front wheel steer/spin, suspension compression, doors, bonnet, boot, pedals, gear levers, and instrument needles with zero heap allocations inside <code>Update()</code>.",
                ]),
                ("h2", "10.3 Automated Verification"),
                ("p", "Keyframe interpolation, quaternion slerp, skinning math, and vehicle rig rest-pose constraints are covered continuously by <code>AnimationAndCameraV373Test</code> and <code>VehicleAnimationTest</code>."),
            ],
        },
    ],
}
