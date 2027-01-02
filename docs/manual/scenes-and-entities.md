# Scenes, Hierarchy & Entities

[← Editor Layout](editor-layout.md) · [Docs Index](../index.md) · Next: [Viewport & Gizmos](viewport-and-gizmos.md)

## Scene Graph & Stable Entity IDs

Every `GameObject` stored in `World` (`include/horizon/Scene/World.hpp`) carries:
- A unique **64-bit unsigned ID** (`uint64_t`). Destroyed IDs are recorded in a tombstone set (`destroyedIds`) so newly created objects never reuse dead IDs.
- Name, tag, visibility flag, optional `parentId`, and `Transform`.
- Components: `Mesh`, `Material`, `Light`, `PhysicsBody`, `AudioSource`, and `std::vector<ScriptComponent>`.

## Working in the Hierarchy Panel

- **Expand/Collapse:** Recursive `ImGui::TreeNodeEx` nodes mirror real parent–child transforms (`World::getWorldModelMatrix()`).
- **Drag-and-Drop Parenting:** Drag any entity onto another to reparent it (`World::canReparent()` blocks cycles and self-parenting), or drop onto **Scene Root** to unparent.
- **Inline Rename:** Press **`F2`** or right-click → **Rename**.
- **Multi-Selection:** `Ctrl+Click` toggles individual entities; `Shift+Click` selects a contiguous range. Synchronized strictly with viewport ray picking and the Inspector.
- **Context Menu:** `Rename`, `Duplicate`, `Delete`, `Create Empty Child`, `Unparent to Root`, `Focus Camera`, `Save as Prefab`.
- **Search:** Press **`Ctrl+F`** to focus the search box (displays parent breadcrumbs on matched children).

## Inspector & Multi-Object Editing

- Displays **Parent** readout with one-click **Unparent** when parented.
- Supports **mixed-value indicators** across multi-selected entities for Visibility, Transform (`Position`, `Rotation`, `Scale` delta drags committing one undo transaction per drag), and PBR Material (`Albedo`, `Unlit`, `Metallic`, `Roughness`).
- Explicit **Reset / Remove** controls across Transform, Mesh, PBR Material, Light, Physics, and Audio Source.
- **C# Scripts:** Public and `[SerializeField]` fields (`float`, `int`, `bool`, `string`, `Vec3`) reflect dynamically into the Inspector and persist in `.hscene` v2.

## Undo / Redo Transactions (`EditorHistory`)

- Pre-edit snapshot transactions group continuous gizmo/slider drags into **one undo step** (`Ctrl+Z` / `Ctrl+Y`).
- Material edits attach **`MaterialUndoPatch`** sidecars so undo/redo stays synchronized across the active `World`, `AssetManager` cache, live FBO preview, and `.hmat` files on disk.

## Scene Saving & Loading (`HORIZON_SCENE 2`)

- Scenes save as human-readable **`HORIZON_SCENE 2`** text files (fully backward compatible with `HORIZON_SCENE 1`).
- Supports hierarchy parenting, PBR material properties, `ALPHA_STATE`, `EXTRA_TEXTURES` (emissive/occlusion maps), `AMBIENT` lighting, and `SCRIPT` / `SCRIPT_FIELD` entries.
- Save anytime with **`Ctrl+S`**. Opening a project via **`ProjectManager::openProjectTransactional()`** stages config, assets, and startup scene in isolated instances — if any load fails, the error is surfaced clearly and the previous open project stays intact without demo-scene fallback.
- Reusable **Prefabs (`.hprefab`)** can be saved from the Hierarchy context menu and spawned via the Asset Browser or viewport drag-and-drop.
