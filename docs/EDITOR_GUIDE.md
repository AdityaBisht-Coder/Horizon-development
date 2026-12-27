# Horizon Studio Editor Guide (v0.31.0)

## Visual Identity

Horizon Studio uses a calm, high-contrast industrial palette:
- **Graphite** primary canvas (`#16171A`)
- **Dark charcoal** panels (`#1F2126`)
- **Antique brass** primary accent (`#C59B4E`)
- **Warm silver** secondary accent (`#C8C4BC`)

## Workspace Layout

- **Menu Bar:** `File`, `Edit`, `Create`, `Play`, `Build`, `View`, `Help → About`
- **Toolbar:** `New`, `Save`, `Undo`, `Redo` | `Move`, `Rotate`, `Scale` | `Global`/`Local` | `Snap` | `Scene View`/`Game View` | `Persp`/`Ortho` | `PLAY (F5)` | `Export`
- **Left Sidebar (`Hierarchy`):** Create primitives/lights, searchable object list, visibility checkboxes, multi-selection (`Ctrl+Click`), right-click context menus (`Duplicate`, `Delete`, `Focus Camera`, `Save as Prefab`), and Saved Scenes quick browser.
- **Central Viewport:** Live OpenGL 3.3 Core offscreen framebuffer (`Framebuffer`) with interactive mouse-driven 3D Move/Rotate/Scale gizmos, antique brass selection box, Local/Global axes, snapping, and Shift uniform scaling.
- **Right Sidebar (`Inspector`):** Name, Tag, Visibility, Transform (pre-edit undo transactions), Mesh selector, **PBR Material** (albedo, metallic, roughness, AO, emissive, alpha, transparency, texture map selectors), Light, **Physics** (`Box`, `Sphere`, `Capsule`, trigger, character controller, mass, restitution, friction, layer readout), Audio Source, **C# Scripts** with live editable `[SerializeField]` properties, and multi-object mixed-value notice with bulk Show/Hide All.
- **Bottom Tabbed Drawer:**
  - `Assets` — Import OBJ/texture, **Reimport Changed**, missing-asset list, registry count, supported formats (`OBJ, BMP, TGA, PPM, WAV`).
  - `Console` — Timestamped logs with level colors and auto-scroll.
  - `Profiler` — FPS/frame-time history, draw stats, `droppedPointLights`, and `PhysicsStats` broadphase/narrowphase timings.
  - `C# Scripting` — Live .NET runtime status, compiler guidance, assembly load, hot-reload, script template generator.
  - `Build & Export` — `Development (Debug)` / `Release` profile selection, selected executable readout, warnings/errors, and atomic export.
  - `Graphics & Lighting` — `Low`/`Medium`/`High` presets, PBR, Shadows, Skybox, **Soft Glow**, Wireframe, Grid, VSync, Exposure, Point Light cap.
- **Status Bar:** Engine version (`0.31.0`), active scene & dirty indicator (`*`), undo count, selection count, FPS, and last status message.

Workspace layout settings persist automatically in `editor_layout.ini`.

## Undo/Redo & Unsaved Changes Protection

- `EditorHistory` uses **pre-edit transactions** (`beginTransaction` → `commitTransaction`) so dragging Position/Rotation/Scale in the Inspector or dragging a 3D viewport gizmo captures the true original state and records exactly **one** undo entry per drag.
- All serialized edits (Name, Tag, Visibility, Transform, Mesh, Material, Light, Physics, Audio, Scripts, Script Fields) push pre-edit undo snapshots and mark the scene dirty (`*`).
- Keyboard shortcuts (`Ctrl+S`, `Ctrl+Z`, `Ctrl+Y`, `Ctrl+D`, `Delete`, `Tab`, `F5`, `Escape`) respect `ImGui::GetIO().WantCaptureKeyboard || WantTextInput` so typing in text fields never triggers accidental shortcuts.
- Switching scenes, loading a demo scene, creating a new project, or pressing `ESC` with unsaved changes opens a **Save & Continue / Don't Save / Cancel** modal dialog.
- Failed project or scene loads open an actionable **Load Error** popup instead of silently replacing your work with the demo scene.

## Asset Importing & Drag-and-Drop

Drop any of these files directly onto the Horizon window:
- `.obj` — Imports mesh into `AssetManager` and spawns a `GameObject`
- `.bmp`, `.tga`, `.ppm` — Loads texture into `AssetManager` and applies to selected object
- `.wav` — Loads audio clip into `AudioEngine`
- `.hscene` — Opens scene (with unsaved-change protection)
- `.hprefab` — Spawns prefab into the active `World`
- `.dll` — Loads C# script assembly into the collectible `AssemblyLoadContext`

## Note on Dear ImGui Docking

This build ships with Dear ImGui `v1.91.9b` (standard master branch), which does not include the optional `docking` branch flags. Panels are organized into a persistent split-pane IDE workspace with collapsible sidebars, bottom drawer tabs, and saved layout dimensions.
