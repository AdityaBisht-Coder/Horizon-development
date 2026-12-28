# Horizon Studio Editor Guide (v0.34.0)

## Visual Identity

Horizon Studio uses a calm, high-contrast industrial palette:
- **Graphite** primary canvas (`#16171A`)
- **Dark charcoal** panels (`#1F2126`)
- **Antique brass** primary accent (`#C59B4E`)
- **Warm silver** secondary accent (`#C8C4BC`)

## Resizable Workspace & Layout Persistence (`v0.33.0`)

- Drag the **5 px vertical/horizontal splitters** between Hierarchy, Scene Viewport, Inspector, and Bottom Drawer to resize any panel. Splitters highlight in antique brass on hover/drag.
- Minimum panel dimensions preserve comfortable Scene Viewport space even at smaller window sizes.
- Layout settings persist in a versioned **`editor_layout.ini`** (`HORIZON_LAYOUT 1`), cleanly separated from `.hscene` files. Legacy unversioned `v0.32.0` files migrate automatically, and corrupted/NaN values sanitize safely back to defaults.
- Toggle panels via `View` menu or `Ctrl+1` (Hierarchy), `Ctrl+2` (Inspector), `Ctrl+3` (Bottom Drawer). Restore defaults anytime via **`View → Reset Workspace Layout`**.

## Tree Hierarchy & Scene Graph (`v0.33.0`)

- Recursive expandable/collapsible tree nodes reflecting real parent–child relationships.
- **Drag-and-drop parenting:** drag any object onto another object to parent it (cycles and self-parenting are prevented by `World::canReparent()`), or drop onto **Scene Root** to unparent.
- **Inline Rename:** press **`F2`** or right-click → `Rename`.
- **Multi-selection:** `Ctrl+Click` toggles individual objects; `Shift+Click` selects a contiguous range. Synchronized strictly with viewport ray picking and Inspector.
- **Context Menu:** `Rename`, `Duplicate`, `Delete`, `Create Empty Child`, `Unparent to Root`, `Focus Camera`, `Save as Prefab`.
- **Search:** press **`Ctrl+F`** to focus the search bar (shows parent breadcrumbs on matched children).

## Inspector & Multi-Object Editing (`v0.33.0`)

- Displays **Parent** readout with one-click **Unparent** button when parented.
- True **multi-object mixed-value indicators** for Visibility, Transform (`Position`, `Rotation`, `Scale` delta drags with a single undo transaction per drag), and PBR Material (`Albedo`, `Unlit`, `Metallic`, `Roughness`).
- Explicit **Reset / Remove** controls across Transform, Mesh, PBR Material, Light, Physics, and Audio Source, plus C# `[SerializeField]` reflection.

## Asset Browser & Viewport Drag-and-Drop (`v0.34.0`)

- **3-Pane Asset Browser:** Left folder tree (with `+ Create Folder`), center **Grid / List** view (persisted in `editor_layout.ini`), and right **Info & Preview** pane.
- **Filtering & Organization:** Search by name/path, filter by type (`Models`, `Textures`, `Audio`, `Scenes`, `Prefabs`, `Scripts`), sort by `Name`/`Type`/`Size`, right-click context menus (`Spawn / Open`, `Reimport`, `Rename...`, `Delete...`), duplicate content-hash badges, and missing dependency warnings.
- **Previews:** Real OpenGL texture thumbnails (`.png`, `.jpg`/`.jpeg`, `.bmp`, `.tga`, `.ppm`), interactive 3D wireframe orbit model preview (`.obj`, `.gltf`, `.glb` — drag to orbit, scroll to zoom, `Reset View`), and audio playback preview (`.wav`).
- **Viewport Drag-and-Drop:** Drag models, textures, prefabs, or scenes directly from the Asset Browser onto the **Scene Viewport**. Multi-mesh glTF/GLB assets preserve node hierarchies, transforms, and PBR materials. All spawns and texture assignments record undo snapshots and mark the scene dirty.

## Viewport Camera Controls & Gizmos (`v0.32.0`, preserved in `v0.34.0`)

| Input | Action |
| --- | --- |
| **RMB + Drag** | Orbit camera around pivot (`[-89°, +89°]`) |
| **MMB + Drag** | Pan camera along view plane |
| **Mouse Wheel** | Smooth exponential zoom (or `orthoSize` in Ortho) |
| **`Q` / `W` / `E` / `R`** | Select / Move / Rotate / Scale tool *(when not in Tab free-fly)* |
| **`F` / `Home`** | Focus selected object bounds / Reset scene view |
| **Left-click / `Ctrl+Click`** | Ray-pick select / Toggle multi-selection |
| **`Escape`** | Cancel active gizmo drag (restores pre-drag transform) |
| **`Ctrl+S` / `Ctrl+Z` / `Ctrl+Y`** | Save / Undo / Redo |
| **`Ctrl+D` / `Delete`** | Duplicate / Delete selected |
| **`F2` / `Ctrl+F`** | Rename selected / Search Hierarchy |
| **`Ctrl+1` / `Ctrl+2` / `Ctrl+3`** | Toggle Hierarchy / Inspector / Bottom Drawer |
| **`F5`** | Play / Stop Mode |
| **`Tab`** *(optional)* | Toggle legacy free-fly capture (`WASD`/`EQ` + mouse) |

All shortcuts respect `ImGui::GetIO().WantCaptureKeyboard || WantTextInput`.
