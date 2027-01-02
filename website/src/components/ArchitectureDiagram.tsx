const SUBSYSTEM_NODES = [
  {
    name: 'Platform & Input',
    detail: 'Window (GLFW 3.4), GLAD OpenGL 3.3 loader, Input & InputMap actions.',
  },
  {
    name: 'AssetManager',
    detail: 'AssetRegistry v2 (.hreg), ObjLoader, GltfLoader (cgltf), stb_image & .hdr textures.',
  },
  {
    name: 'World & Scene',
    detail: 'GameObject hierarchy, HORIZON_SCENE 2, .hmat materials, InstancedGroup, lighting.',
  },
  {
    name: 'Renderer',
    detail: 'OpenGL 3.3 Core PBR, directional PCF shadows, fog, HDR skybox, LOD, GpuTimerRing.',
  },
  {
    name: 'Physics Backends',
    detail: 'Built-in spatial-hash PhysicsWorld (default) + HorizonJolt (Jolt v5.7.0 PIMPL).',
  },
  {
    name: 'Audio Backends',
    detail: '32-voice 44.1 kHz WaveOut 3D mixer + WMF decoding; optional FmodAudioBackend (OFF).',
  },
  {
    name: 'ScriptEngine',
    detail: 'CoreCLR hostfxr hosting Horizon.Runtime.dll & Horizon.Core.dll over C-ABI v4.',
  },
  {
    name: 'Horizon Studio',
    detail: 'Dear ImGui v1.91.9b editor, EditorHistory, EditorLayout, ViewportInteraction.',
  },
];

export function ArchitectureDiagram() {
  return (
    <div className="arch-diagram" role="region" aria-label="Horizon Engine architecture diagram">
      <div className="arch-entry">
        <span className="arch-title">src/main.cpp</span>
        <span className="arch-sub">CLI parsing (--project, --game, --scene, --physics, --run-benchmarks)</span>
      </div>
      <div className="arch-connector" aria-hidden="true" />
      <div className="arch-core">
        <span className="arch-title">Engine (include/horizon/Engine.hpp)</span>
        <span className="arch-sub">
          Explicit by-value subsystem ownership · 120 Hz fixed-timestep vehicle/script loop · Reverse-order teardown
        </span>
      </div>
      <div className="arch-layers">
        {SUBSYSTEM_NODES.map((node) => (
          <div key={node.name} className="arch-node">
            <strong>{node.name}</strong>
            <span>{node.detail}</span>
          </div>
        ))}
      </div>
      <div className="arch-stage-bar">
        EngineInitStage: Uninitialized → WindowReady → GladReady → InputReady → AudioReady →
        ScriptingReady → ImGuiContextReady → ImGuiGlfwReady → ImGuiGl3Ready → RendererReady →
        ViewportFboReady → FullyInitialized
      </div>
    </div>
  );
}
