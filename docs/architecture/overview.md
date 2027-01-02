# Engine Architecture Overview

[← Profiling](../manual/profiling-and-benchmarks.md) · [Docs Index](../index.md) · Next: [Rendering Pipeline](rendering-pipeline.md)

## Design Philosophy

Horizon Engine (`v0.39.2`) is a single-binary **C++20** runtime and desktop editor (**Horizon Studio**) targeting lightweight performance on **OpenGL 3.3 Core** hardware (including integrated GPUs), paired with **.NET 8+ CoreCLR C# scripting** over a versioned C-ABI (`kScriptingAbiVersion = 4`).

## Top-Level Subsystem Ownership (`include/horizon/Engine.hpp`)

`Engine` owns all core subsystems explicitly by value (zero hidden service-locator singletons) and tracks startup progress via `EngineInitStage`:

```text
Uninitialized -> WindowReady -> GladReady -> InputReady -> AudioReady
              -> ScriptingReady -> ImGuiContextReady -> ImGuiGlfwReady
              -> ImGuiGl3Ready -> RendererReady -> ViewportFboReady -> FullyInitialized
```

| Subsystem | Headers | Status in `v0.39.2` |
| --- | --- | --- |
| **Platform & Input** | `Window.hpp`, `Input.hpp`, `Input/InputMap.hpp` | **Implemented** |
| **Core & Profiling** | `Core/{Version,Math,Logger,Profiler,Benchmark}.hpp` | **Implemented** |
| **Scene & Materials** | `Scene/{World,GameObject,Transform,Mesh,Material,MaterialAsset,Light,PhysicsBody,AudioSource,ScriptComponent,Prefab,SceneSerializer,SceneStorage}.hpp` | **Implemented** (`HORIZON_SCENE 2`, `HORIZON_MATERIAL 1`) |
| **Assets & Registry** | `Assets/{AssetManager,AssetRegistry,ObjLoader,GltfLoader}.hpp` | **Implemented** (`HORIZON_ASSET_REGISTRY 2`) |
| **Renderer** | `Renderer.hpp`, `Shader.hpp`, `Camera.hpp`, `Renderer/{Framebuffer,Texture,GpuTimer,GraphicsSettings,EnvironmentSystems}.hpp` | **Implemented** (OpenGL 3.3 Core) |
| **Physics & Jolt** | `Physics/{PhysicsWorld,PhysicsBackend}.hpp`, `Physics/Jolt/JoltPhysicsBackend.hpp` | **Implemented** (`Horizon` default, `Jolt v5.7.0` via `--physics jolt`) |
| **Vehicle Physics** | `Physics/VehiclePhysics/*.hpp` (7 headers) | **Implemented** (C++ / runtime; custom runner & C# ABI v4) |
| **Audio & FMOD** | `Audio/{AudioEngine,AudioBackend,BuiltInAudioBackend,FmodAudioBackend,VehicleAudio}.hpp` | **Implemented** (Built-in default; FMOD compile-time optional `OFF`) |
| **Animation** | `Animation/{AnimationSystem,VehicleAnimation,VehicleLighting}.hpp` | **C++ / Library Only** (`AnimationSystem` not yet wired into Editor/Renderer UI) |
| **Scripting** | `Scripting/{ScriptInterop,DotNetHost,ScriptCompiler,ScriptEngine}.hpp`, `managed/` | **Implemented** (`C-ABI v4`, `.NET 8+`) |
| **Editor** | `Editor/{Editor,EditorHistory,EditorLayout,EditorPreferences,EditorTheme,ViewportInteraction}.hpp` | **Implemented** |
| **WorldGen & UI** | `WorldGen/*.hpp` (11 headers), `UI/{VehicleHUD,WorldSelectionMenu}.hpp`, `VFX/*.hpp`, `Vehicle/*.hpp` | **C++ / Library Only** (used by custom runners & CTest; not part of core Editor tabs) |

## Subsystem Dependency Flow

```text
  src/main.cpp (CLI parsing)
        │
        ▼
      Engine ──► Window (GLFW 3.4) + GLAD (OpenGL 3.3 Core) + Input
        ├──► AssetManager ──► AssetRegistry (v2) + ObjLoader + GltfLoader + TextureLoader
        ├──► World ──► GameObject[] + InstancedGroup[] + SceneLightingSettings
        ├──► PhysicsWorld (+ optional HorizonJolt PIMPL in ScriptEngine)
        ├──► AudioEngine (32-voice WaveOut/WMF) / optional FmodAudioBackend
        ├──► ScriptEngine ──► DotNetHost (hostfxr) ──► Horizon.Runtime.dll ──► Horizon.Core.dll
        ├──► Renderer ──► Framebuffer (offscreen viewport) + GpuTimerRing
        └──► Editor (Dear ImGui v1.91.9b) + EditorHistory + ViewportInteraction
```

## Frame Loop Summary

1. Poll GLFW window/input events and update delta time (`Profiler::recordFrame()`, skipping frame 0).
2. Accumulate fixed-timestep physics ticks (`fixedUpdateScripts()` + `stepAllVehicles()` at 120 Hz, built-in `PhysicsWorld` step).
3. Update active scripts (`Update(dt)`), sync transforms, and tick audio listener/voices.
4. Render directional shadow pass (`Shadow` GPU query) and main PBR/skybox/instanced pass (`Main` GPU query) into `viewportFbo`.
5. Render Dear ImGui editor chrome (skipped in `--game` standalone mode) and swap buffers.
