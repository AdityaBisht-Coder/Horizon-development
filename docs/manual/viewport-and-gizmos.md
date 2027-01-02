# Viewport Navigation & Gizmos

[← Scenes & Entities](scenes-and-entities.md) · [Docs Index](../index.md) · Next: [Assets & Materials](assets-and-materials.md)

## Camera Controls

| Input | Action |
| --- | --- |
| **RMB + Drag** | Orbit camera around pivot (pitch clamped `[-89°, +89°]`) |
| **MMB + Drag** | Pan camera along the view plane (distance-scaled) |
| **Mouse Wheel** | Smooth exponential zoom (or `orthoSize` in Orthographic mode) |
| **`F`** | Focus camera on selected object bounds (falls back to scene bounds) |
| **`Home`** | Reset scene view |
| **`Tab`** *(optional)* | Toggle legacy free-fly capture (`WASD`/`EQ` + mouse) |

Hovering over the viewport never rotates the camera. All keyboard shortcuts respect `ImGui::GetIO().WantCaptureKeyboard || WantTextInput`.

## Ray-Based Object Picking

Implemented in `include/horizon/Editor/ViewportInteraction.hpp`:
- Uses Gauss-Jordan 4×4 matrix inversion and NDC unprojection (Perspective & Orthographic).
- Performs transformed-AABB broadphase followed by double-sided Möller–Trumbore ray-vs-triangle picking against real scene geometry, plus proxy spheres for meshless lights.
- **Left-click** selects; **`Ctrl+Click`** toggles multi-selection; clicking empty space deselects.

## Interactive 3D Transform Gizmos

| Shortcut | Tool | Visual Handle |
| --- | --- | --- |
| **`Q`** | Select | No gizmo |
| **`W`** | Move | Axis shafts + 4-fin cones |
| **`E`** | Rotate | 48-segment X/Y/Z 3D rings with tangent drag |
| **`R`** | Scale | Axis shafts + end-cubes + antique-brass center uniform handle (`Shift` for uniform scale) |

- Gizmos scale adaptively with camera distance and support **Local / Global** orientation toggles.
- Toggle **`Snap`** and adjust increments in **`SnapCfg`** (defaults: `0.5` units, `15°`, `0.1` scale).
- **Interaction Priority:** `GizmoDrag` > `CameraOrbit`/`CameraPan` > `ObjectPick` > Editor UI.
- Press **`Escape`** during a gizmo drag to cancel and restore the exact pre-drag transform. Completing a multi-object drag commits a single `EditorHistory` undo transaction.

## Shortcut Summary

| Shortcut | Action |
| --- | --- |
| `Ctrl+S` | Save scene |
| `Ctrl+Z` / `Ctrl+Y` | Undo / Redo |
| `Ctrl+D` / `Delete` | Duplicate / Delete selected |
| `F2` / `Ctrl+F` | Rename selected / Search Hierarchy |
| `Ctrl+1` / `Ctrl+2` / `Ctrl+3` | Toggle Hierarchy / Inspector / Bottom Drawer |
| `F5` | Play / Stop Mode |
