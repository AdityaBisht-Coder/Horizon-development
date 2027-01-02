# Editor Layout & Panels

[← First Project](../getting-started/first-project.md) · [Docs Index](../index.md) · Next: [Scenes & Entities](scenes-and-entities.md)

## Visual Identity

Horizon Studio uses a calm, high-contrast industrial palette:
- **Graphite** primary canvas (`#16171A`)
- **Dark charcoal** panels (`#1F2126`)
- **Antique brass** primary accent (`#C59B4E`)
- **Warm silver** secondary accent (`#C8C4BC`)

## Resizable Split-Pane Workspace

> **Implementation note:** Horizon Studio uses the non-docking Dear ImGui `v1.91.9b` master branch. Panels are arranged in resizable split panes rather than floating dockable windows.

- Drag the **5 px vertical or horizontal splitters** between **Hierarchy**, **Scene Viewport**, **Inspector**, and **Bottom Drawer** to resize panels. Splitters highlight in antique brass on hover/drag.
- Minimum panel clamps keep the Scene Viewport usable at smaller resolutions (e.g., `1280×720`).
- Layout state persists atomically in **`editor_layout.ini`** (`HORIZON_LAYOUT 1`), cleanly separated from `.hscene` scene files. Legacy unversioned files migrate automatically, and corrupted/NaN values sanitize safely back to defaults.
- Toggle panels via the **`View`** menu or **`Ctrl+1`** (Hierarchy), **`Ctrl+2`** (Inspector), **`Ctrl+3`** (Bottom Drawer). Restore defaults with **`View → Reset Workspace Layout`**.

## Main Panels & Bottom Drawer Tabs

| Area | Implemented Contents |
| --- | --- |
| **Top Toolbar** | `New`, `Save`, `Undo`, `Redo`, `Select`/`Move`/`Rotate`/`Scale`, `Local`/`Global`, `Snap`/`SnapCfg`, `Focus`, `Reset`, `Scene`/`Persp`, **`PLAY (F5)`**, `Export` |
| **Hierarchy** | Recursive scene tree, quick-add buttons (`+ Cube`, `+ Sphere`, `+ Light`, `+ Empty`), search (`Ctrl+F`), saved scenes list |
| **Scene Viewport** | Live OpenGL 3.3 Core render inside an offscreen FBO, gizmos, ray picking, drag-and-drop asset spawning |
| **Inspector** | Selected entity name/tag/visibility/parent, Transform, Mesh, PBR Material, Light, Physics, Audio Source, and C# `[SerializeField]` scripts |
| **Bottom Drawer Tabs** | **Assets**, **Console**, **Profiler**, **C# Scripting**, **Build & Export**, **Graphics & Lighting**, **Materials** |

## Welcome Screen & About Dialog

- Launching without `--game`, `--project`, or `--scene` displays the **Horizon Studio Welcome Screen** with Create/Open Project, Continue to Demo Scene, recent projects history, default project storage directory, release notes, and documentation shortcuts.
- **Help → About** displays the engine version synchronized directly from `include/horizon/Core/Version.hpp` (`0.39.2`).
