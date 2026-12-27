# Horizon Studio Editor Guide (v0.30.0)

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
- **Central Viewport:** Live OpenGL 3.3 Core offscreen framebuffer (`Framebuffer`) displaying selection highlight box in antique brass and Local/Global gizmo axes.
- **Right Sidebar (`Inspector`):** Name, Tag, Visibility, Transform (with snapping), Mesh selector, **PBR Material** (albedo, metallic, roughness, AO, emissive, alpha, transparency, texture map selectors), Light, **Physics** (`Box`, `Sphere`, `Capsule`, trigger, character controller, mass, restitution, friction, layer readout), Audio Source, and **C# Scripts** with live editable `[SerializeField]` properties.
- **Bottom Tabbed Drawer:** `Assets`, `Console`, `Profiler`, `C# Scripting`, `Build & Export`, `Graphics & Lighting`.
- **Status Bar:** Engine version, active scene & dirty indicator, selection count, FPS/ms, and last status message.

Workspace layout settings persist automatically in `editor_layout.ini`.

## Drag & Drop Asset Importing

Drop any of these files directly onto the Horizon window:
- `.obj` — Imports mesh into `AssetManager` and spawns a `GameObject`
- `.bmp`, `.tga`, `.ppm` — Loads texture into `AssetManager` and applies to selected object
- `.wav` — Loads audio clip into `AudioEngine`
- `.hscene` — Opens scene (with unsaved-change protection)
- `.hprefab` — Spawns prefab into the active `World`
- `.dll` — Loads C# script assembly into the collectible `AssemblyLoadContext`

## Note on Dear ImGui Docking

This build ships with Dear ImGui `v1.91.9b` (standard master branch), which does not include the optional `docking` branch flags. Panels are organized into a persistent split-pane IDE workspace with collapsible sidebars, bottom drawer tabs, and saved layout dimensions.
