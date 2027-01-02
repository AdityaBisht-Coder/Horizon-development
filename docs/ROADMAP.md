# Horizon Engine — Development Roadmap (`v0.39.2` → `v0.40.0+`)

Horizon Engine remains committed to **C++20**, **OpenGL 3.3 Core**, **GLFW 3.4**, **Dear ImGui `v1.91.9b`**, **.NET 8+ CoreCLR C# scripting (`C-ABI v4`)**, lightweight performance on integrated GPUs, and free MIT-licensed open-source development.

Dates are intentionally omitted for future milestones—releases ship when acceptance criteria are genuinely met and verified.

---

## Completed Releases (Through `v0.39.2`)

- **`v0.39.2` — Jolt Physics Runtime Connection:** Live backend dispatch (`horizon` default / `jolt` via `--physics jolt` or Editor selector), anti-roll bar unit fix, low-speed slip regularization, `JoltRuntimeTest`.
- **`v0.39.1` — Jolt Physics `v5.7.0` Backend Prototype:** Isolated `HorizonJolt` static library (`HORIZON_ENABLE_JOLT=ON` by default, MIT), `JoltPhysicsTest`, A/B benchmarks.
- **`v0.39.0` — Vehicle Physics & Dynamics:** Dedicated `VehiclePhysics` module, 120 Hz fixed-step loop, `.hveh` config format, **C-ABI v4** `Vehicle` API & telemetry, `VehiclePhysicsV390Test`.
- **`v0.38.0` — Rendering & Environment Foundations:** GPU `InstancedGroup`, Gribb–Hartmann `Frustum` culling, multi-level `LODGroup`, atmospheric `FogSettings`, `RenderingV380Test`.
- **`v0.37.5` — HDR Environment & Readiness:** Radiance `.hdr` equirectangular skybox decoding, roughness/Fresnel environment reflections, `EnvV375Test`.
- **`v0.37.4` — Multi-Voice Audio & Memory Optimization:** 32-voice stereo 44.1 kHz WaveOut mixer, 3D spatial attenuation/panning, Windows Media Foundation decoding (`.mp3`, `.m4a`, `.aac`, `.wma`, `.flac`), lazy mesh CPU buffers, `AudioAndMemoryV374Test`.
- **`v0.37.3` — Animation System & C# Camera/Input APIs (ABI v3):** `AnimationSystem` (`Quat`, keyframe `Step`/`Linear`/`CubicSpline`, `SkinData` CPU skinning, `GltfAnimationLoader`, `ProceduralAnimation`), C# `Camera` & mouse/axis `Input`, `AnimationAndCameraV373Test`.
- **`v0.37.2` — GLB Importer & Rendering Reliability:** Exact `node->matrix` decomposition, `KHR_materials_pbrSpecularGlossiness`, alpha modes, emissive/occlusion maps, `GltfV372Test`.
- **`v0.37.1` — Transactional Project-Opening Hotfix:** `ProjectManager::openProjectTransactional()`, safe rollback on failed startup scene load, `ProjectOpenHotfixTest`.
- **`v0.37.0` — Stability & Reliability:** Atomic `.hproj`/layout saves, `MaterialUndoPatch` synced undo/redo, `--run-benchmarks`, `StabilityV37Test`.
- **`v0.36.0` — Advanced Profiler:** Async `GL_TIME_ELAPSED` GPU timer ring, 2×2 real-time graphs, `ProfilerAdvancedTest`.
- **`v0.35.0` — Professional Material Editor:** Reusable `.hmat` PBR materials, live FBO preview, `MaterialAssetTest`.
- **`v0.34.0–v0.34.2` — Asset Pipeline & Embedded GLB Textures:** 3-pane Asset Browser, `cgltf`/`stb_image`, Asset Registry v2 (`HORIZON_ASSET_REGISTRY 2`), Welcome Screen.
- **`v0.33.0` — Editor Refinement:** Resizable split panes (`HORIZON_LAYOUT 1`), tree hierarchy parenting, multi-object Inspector, `EditorRefinementTest`.
- **`v0.32.0` — Viewport Interaction:** Orbit/pan/zoom camera, Möller–Trumbore ray picking, 3D gizmos, `ViewportInteractionTest`.

See [CHANGELOG.md](../CHANGELOG.md) for detailed release notes.

---

## Planned: `v0.40.0` — Documentation, Governance & Ecosystem Modernization

- **Phase 1 (In Progress):** Technical accuracy fixes across public docs, GitHub governance (`CONTRIBUTING.md`, `SECURITY.md`, `CODE_OF_CONDUCT.md`, issue/PR templates), Windows CI + Docs validation workflows, and updated `BUILDING.md` / `THIRD_PARTY_NOTICES.md`.
- **Phase 2:** Restructured `docs/` portal (Getting Started, User Manual, Living Architecture, Developer Guide, CLI Reference, Tutorials) replacing scattered point-in-time reports.
- **Phase 3:** Rebuilt Official PDF Handbook with embedded real Horizon Studio screenshots, cross-platform font fallback, and Jolt/FMOD/Rendering-v0.38/Animation chapters.
- **Phase 4:** Doxygen comments on `include/horizon/**/*.hpp`, XML doc comments on `managed/Horizon.Core/*.cs`, and automated API reference generation.

## Future Targets (Unscheduled)

- Wiring `AnimationSystem` CPU skinning and keyframe playback directly into the Editor UI and main `Renderer` draw path.
- Multi-pass HDR post-processing inside the core `Renderer` (separable Gaussian bloom, SSAO, CSM, SSR).
- Visual 2D UI/HUD layout tooling and improved C# diagnostics/IDE debugging workflows.
- Cross-platform Linux/macOS build and packaging validation.
- Ogg Vorbis audio decoding and code-signed Windows installers.
