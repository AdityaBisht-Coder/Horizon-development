# Horizon Studio Editor Guide (v0.32.0)

## Visual Identity

Horizon Studio uses a calm, high-contrast industrial palette:
- **Graphite** primary canvas (`#16171A`)
- **Dark charcoal** panels (`#1F2126`)
- **Antique brass** primary accent (`#C59B4E`)
- **Warm silver** secondary accent (`#C8C4BC`)

## Viewport Camera Controls (`v0.32.0`)

Hovering over the viewport **never** rotates the camera. Navigation requires holding the dedicated mouse button:

| Input | Action |
| --- | --- |
| **Right Mouse Button + Drag** | Orbit camera around pivot (clamped `[-89°, +89°]`, never flips) |
| **Middle Mouse Button + Drag** | Pan camera along view plane (distance-scaled) |
| **Mouse Wheel** | Smooth exponential zoom toward/away from pivot (or `orthoSize` in Ortho) |
| **`F`** | Focus selected object bounds (falls back to scene bounds if nothing selected) |
| **`Home`** | Reset camera to default scene view |
| **`Escape`** | Cancel active gizmo drag or camera gesture (restores pre-drag transform without creating undo entry) |
| **`Tab`** *(optional)* | Toggle legacy free-fly capture (`WASD`/`EQ` + mouse) |

## Object Selection & Ray Picking (`v0.32.0`)

- **Left-click** directly on a visible mesh to select it (broadphase world-AABB + double-sided Möller–Trumbore ray-vs-triangle picking against actual mesh geometry; enabled meshless lights use a compact 0.35 m proxy sphere).
- **Left-click empty space** to clear selection.
- **`Ctrl + Left-click`** to toggle an object in multi-selection.
- Selection is strictly synchronized with the **Hierarchy** sidebar and **Inspector**. Hidden and destroyed entities are ignored, and deleted entities are pruned automatically.
- Clicking a gizmo handle takes priority over object selection and camera navigation.

## Interactive 3D Transform Gizmos (`v0.32.0`)

Switch tools using the toolbar (**`Select`**, **`Move`**, **`Rotate`**, **`Scale`**):
- **Move:** Red X, green Y, and blue Z shafts with 4-fin arrowhead cones. Axis-constrained translation.
- **Rotate:** Full 48-segment red X, green Y, and blue Z 3D rotation rings with tangent-projected drag math.
- **Scale:** X/Y/Z shafts with 3D end-cube handles plus an **Antique Brass center Uniform handle** (or hold **`Shift`** while dragging). Scale is clamped `>= 0.05`.
- **Distance Scaling:** Gizmos resize dynamically with camera distance so handles remain usable zoomed in or out.
- **Hover & Active Feedback:** Hovered axes brighten; active dragged axes highlight in warm gold.
- **Local / Global Toggle:** Switches both gizmo orientation and manipulation axes between world space and object-local space.
- **Snapping (`Snap` + `SnapCfg`):** Configurable increments persisted in `editor_layout.ini` — defaults: **Translation `0.5` units**, **Rotation `15°`**, **Scale `0.1`**.
- **Multi-Object & Undo/Redo:** Dragging translates/rotates/scales all selected entities together and commits **one** `EditorHistory` undo entry per completed drag (or cancels cleanly on `Escape`).

## Workspace Layout

- **Menu Bar:** `File`, `Edit`, `Create`, `Play`, `Build`, `View`, `Help → About`
- **Toolbar:** `New`, `Save`, `Undo`, `Redo` | `Select`, `Move`, `Rotate`, `Scale` | `Global`/`Local` | `Snap`, `SnapCfg` | `Focus`, `Reset`, `Scene`/`Game`, `Persp`/`Ortho` | `PLAY (F5)` | `Export`
- **Left Sidebar (`Hierarchy`):** Create primitives/lights, searchable object list, visibility checkboxes, multi-selection (`Ctrl+Click`), context menus (`Duplicate`, `Delete`, `Focus Camera`, `Save as Prefab`), Saved Scenes list.
- **Right Sidebar (`Inspector`):** Name, Tag, Visibility, Transform (pre-edit undo transactions), Mesh, PBR Material, Light, Physics (`Box`, `Sphere`, `Capsule`), Audio Source, C# Scripts with editable `[SerializeField]` properties, and multi-object mixed-value notice.
- **Bottom Tabbed Drawer:** `Assets`, `Console`, `Profiler`, `C# Scripting`, `Build & Export`, `Graphics & Lighting`.
- **Status Bar:** Version (`0.32.0`), active scene & dirty indicator (`*`), undo count, selection count, FPS, and status message.

## Known Limitations

- **GUI verification status:** All viewport math, ray picking, gizmo hit-testing, snapping, cancel, and interaction-priority rules are covered by automated headless tests (`ViewportInteractionTest`); interactive visual inspection on a display-equipped Windows GPU session is required to confirm final cursor feel and OpenGL line thickness/readability.
- **Dear ImGui Docking:** Ships with Dear ImGui `v1.91.9b` master branch (no `docking` branch); uses a persistent split-pane IDE layout.
- **Physics / Rendering:** Box colliders remain axis-aligned AABBs (no OBB), Soft Glow is a single-pass bright lift (not full HDR separable bloom), and point lights cap at 8.
