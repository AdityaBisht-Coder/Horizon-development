"""Part III — Learning the Editor (Chapters 7–11)."""

PART = {
    "key": "part3",
    "part_num": "Part III",
    "title": "Learning the Editor",
    "subtitle": "Mastering Horizon Studio, creating projects, organizing scenes, inspecting components, and manipulating objects.",
    "intro": (
        "Horizon Studio is your creative workspace. Built with Dear ImGui and styled in Horizon's signature "
        "Graphite (#16171A), Dark Charcoal (#1F2126), Antique Brass (#C59B4E), and Warm Silver (#C8C4BC) "
        "theme, it keeps every essential tool visible without visual clutter."
    ),
    "chapters": [
        {
            "num": 7,
            "key": "ch07",
            "title": "First Look at Horizon Studio",
            "blocks": [
                ("lead", "When you launch <code>Horizon.exe</code> without command-line flags, Horizon Studio opens directly into a clean split-pane IDE layout. Your preferred panel sizes, active bottom tab, visibility toggles, and snapping settings persist automatically in <code>editor_layout.ini</code>."),
                ("callout", "NOTE", "Horizon v0.37.1 ships with Dear ImGui <code>v1.91.9b</code> (standard master branch), which does <b>not</b> include the optional <code>docking</code> branch. Instead, Horizon provides interactive 5 px <b>resizable splitters</b> with antique-brass hover highlights, minimum viewport protection, and atomically saved versioned <code>editor_layout.ini</code> (<code>HORIZON_LAYOUT 1</code>) persistence."),
                ("h2", "7.1 Every Panel and Control"),
                ("table",
                 ["UI Region", "Exact Menus / Controls", "Purpose"],
                 [
                     ["<b>Main Menu Bar</b>", "<code>File</code>, <code>Edit</code>, <code>Create</code>, <code>Play</code>, <code>Build</code>, <code>View</code>, <code>Help</code>", "Project/scene management, undo/redo, object creation, Play Mode, C# <code>.csproj</code> generation, panel toggles, About dialog."],
                     ["<b>Top Toolbar</b>", "<code>New</code>, <code>Save</code>, <code>Undo</code>, <code>Redo</code> | <code>Select</code>/<code>Move</code>/<code>Rotate</code>/<code>Scale</code> | <code>Global</code>/<code>Local</code> | <code>Snap</code>, <code>SnapCfg</code> | <code>Focus</code>, <code>Reset</code> | <code>Scene</code>/<code>Game</code> | <code>Persp</code>/<code>Ortho</code> | <code>PLAY (F5)</code> | <code>Export</code>", "Fast one-click access to transform tools, snapping increments, camera framing, live gameplay testing, and standalone exporting."],
                     ["<b>Left Sidebar (Hierarchy)</b>", "<code>+ Cube</code>, <code>+ Sphere</code>, <code>+ Light</code>, <code>+ Empty</code>, search box (<code>Ctrl+F</code>), recursive tree nodes, drag-and-drop parenting, <code>Scene Root</code> bar, inline <code>F2</code> rename, <code>Shift+Click</code> range select, Saved Scenes list", "Organize parent–child scene hierarchies with cycle prevention, search breadcrumbs, multi-select, and prefab creation."],
                     ["<b>Central 3D Viewport</b>", "Offscreen OpenGL 3.3 FBO, ray-based object picking, antique brass selection boxes, 3D Move/Rotate/Scale gizmos, Asset Browser drop target", "Navigate via RMB orbit / MMB pan / wheel zoom, click to select, drag gizmos, and drop models, textures, or prefabs directly into the scene."],
                     ["<b>Right Sidebar (Inspector)</b>", "Parent readout/Unparent, multi-object mixed-value Transform &amp; Material delta editing, Reset/Remove buttons, Light, Physics, Audio Source, C# Scripts", "Edit single or multiple selected objects with pre-edit undo transactions and dirty-state tracking."],
                     ["<b>Bottom Drawer (7 Tabs)</b>", "<code>Assets</code>, <code>Console</code>, <code>Profiler</code>, <code>C# Scripting</code>, <code>Build &amp; Export</code>, <code>Graphics &amp; Lighting</code>, <code>Materials</code>", "Browse/preview assets, view logs, monitor async GPU timings &amp; run 5 benchmarks, manage C# DLLs, export games, adjust 5 quality presets, and edit reusable <code>.hmat</code> PBR materials with a live OpenGL FBO preview."],
                     ["<b>Status Bar</b>", "Version, scene name + <code>*</code> dirty flag, undo count, selected count, FPS, status message", "At-a-glance health and unsaved-changes awareness."],
                 ],
                 [0.20, 0.42, 0.38]),
                ("h2", "7.2 Protection Against Unsaved Changes &amp; Load Errors"),
                ("ul", [
                    "<b>Dirty-state tracking:</b> Every serialized edit (Transform, Name, Tag, Visibility, Mesh, Material, Light, Physics, Audio, Scripts) appends <code>*</code> next to the scene name in the status bar.",
                    "<b>Unsaved Changes Modal:</b> Switching scenes, clicking <i>New</i>, loading the demo scene, creating a new project, or pressing <code>ESC</code> when dirty opens a <b>Save &amp; Continue / Don't Save / Cancel</b> dialog.",
                    "<b>Load Error Popup &amp; Transactional Project Open (v0.37.1):</b> If a project configuration (<code>.hproj</code>) or its startup scene fails to load (missing or corrupted), <code>ProjectManager::openProjectTransactional()</code> rolls back completely, returns <code>false</code>, preserves the exact error message in the Welcome Screen and Load Error modal, refuses to overwrite the asset registry, never falls back to the demo scene, and leaves any previously open project intact.",
                ]),
            ],
        },
        {
            "num": 8,
            "key": "ch08",
            "title": "Creating Your First Project",
            "blocks": [
                ("lead", "A <b>Project</b> bundles your configuration (<code>.hproj</code>), startup scene, assets, scripts, prefabs, and asset registry (<code>asset_registry.hreg</code>) inside a single portable folder."),
                ("h2", "8.1 Step-by-Step: Creating a Project"),
                ("ol", [
                    "Launch <b>Horizon Studio</b> from the Start Menu or <code>Horizon.exe</code>.",
                    "Open <b>File → New Project...</b> from the main menu bar.",
                    "Enter a <b>Name</b> (for example, <code>MyFirstGame</code>) and a parent <b>Location</b> outside Program Files (for example, <code>C:\\Users\\&lt;You&gt;\\Documents\\Horizon Projects</code>).",
                    "Select one of the two verified starter templates: <b>Empty 3D (PBR)</b> (creates a SunLight, grid Ground, and metallic BrassCube) or <b>Sky Collector (C#)</b> (copies the playable demo scene and generates <code>scripts/GameController.cs</code>).",
                    "Click <b>Create Project</b>. Horizon creates the folders, saves <code>&lt;Name&gt;.hproj</code>, saves <code>scenes/main.hscene</code>, initializes <code>asset_registry.hreg</code>, scans <code>assets/</code>, and opens the new scene automatically.",
                ]),
                ("h2", "8.2 Generated Project Directory Structure"),
                ("code", "text",
                 "MyFirstGame\\\n"
                 "├── MyFirstGame.hproj         # Project manifest (HORIZON_PROJECT 1)\n"
                 "├── asset_registry.hreg       # Stable GUID asset registry (auto-managed)\n"
                 "├── assets\\                   # Models (.obj/.gltf/.glb), textures (.png/.jpg/.bmp/.tga/.ppm), audio (.wav)\n"
                 "├── scenes\\\n"
                 "│   └── main.hscene           # Startup scene (HORIZON_SCENE 2)\n"
                 "├── scripts\\                  # C# source files & compiled *.Scripts.dll\n"
                 "└── prefabs\\                  # Reusable .hprefab templates",
                 "Project layout created by ProjectManager::createProject()"),
                ("h2", "8.3 Saving and Reopening Projects"),
                ("p", "Press <b>Ctrl+S</b> (or <b>File → Save Scene</b>) to save changes to your active <code>.hscene</code>. <code>ProjectManager::save()</code> and <code>SceneSerializer::save()</code> write atomically via flushed temporary files and OS rename. Reopen projects directly into Horizon Studio via the <b>Welcome Screen</b> (Recent Projects + native Windows <code>.hproj</code> picker) or <code>--project &lt;path.hproj&gt;</code>, or directly into playable standalone mode via <code>--game &lt;path.hproj&gt;</code>. Switching projects cleanly resets stale asset caches, undo history, selections, Material Editor state, and benchmark state."),
            ],
        },
        {
            "num": 9,
            "key": "ch09",
            "title": "Understanding Scenes and Entities",
            "blocks": [
                ("lead", "Every playable area, level, or prototype in Horizon Engine is stored in a <b>Scene</b> (<code>.hscene</code>). Inside a scene, a <code>World</code> container owns a list of <b>Entities</b> (<code>GameObject</code> instances)."),
                ("diagram", "entity_component"),
                ("h2", "9.1 Entities and Stable Lifetime IDs"),
                ("p", "Every <code>GameObject</code> has a unique 64-bit unsigned integer ID (<code>uint64_t</code>) assigned by <code>World</code>. Starting in <b>v0.31.0</b>, when an entity is removed, its ID is added to a <code>destroyedIds</code> <b>tombstone set</b>. Newly created objects never reuse a destroyed entity's ID—preventing C# scripts from accidentally reading or modifying the wrong object through a stale handle."),
                ("h2", "9.2 Parent–Child Relationships"),
                ("p", "Horizon supports hierarchical parenting via <code>parentId</code>. Child transforms are evaluated relative to their parent using <code>World::getWorldModelMatrix()</code> (up to a safe depth limit of 32 to prevent cycles). Deleting a parent automatically unparents its children (<code>parentId = 0</code>) rather than deleting or corrupting them."),
                ("diagram", "scene_hierarchy"),
                ("h2", "9.3 Working in the Hierarchy Panel"),
                ("ul", [
                    "<b>Create:</b> Use <code>+ Cube</code>, <code>+ Sphere</code>, <code>+ Light</code>, or <b>Create</b> menu (<code>Cube</code>, <code>Plane</code>, <code>Sphere</code>, <code>Cylinder</code>, <code>Pyramid</code>, <code>Point Light</code>, <code>Empty Object</code>).",
                    "<b>Select &amp; Multi-Select:</b> Left-click an object to select it. Hold <b>Ctrl+Click</b> to select multiple objects (shows mixed-value notice and bulk <i>Show All / Hide All</i> in the Inspector).",
                    "<b>Search:</b> Type in the Hierarchy search field to filter objects by name or tag in real time.",
                    "<b>Context Menu (Right-Click):</b> <code>Duplicate</code>, <code>Delete</code>, <code>Focus Camera</code>, or <code>Save as Prefab</code> (writes a reusable <code>.hprefab</code> file).",
                    "<b>Saved Scenes List:</b> Click <code>Refresh</code> to browse and switch between <code>.hscene</code> files inside the project folder.",
                ]),
                ("h2", "9.4 Scene Portability"),
                ("p", "<code>SceneSerializer::save()</code> writes scenes atomically via a temporary file and OS rename so a crash never corrupts your saved scene. When a <code>projectRoot</code> is provided, custom <code>.obj</code> model paths are saved relative to the project folder. On load, legacy absolute paths inside the project root are safely migrated to relative paths—and missing assets log an error rather than crashing."),
            ],
        },
        {
            "num": 10,
            "key": "ch10",
            "title": "Understanding the Inspector",
            "blocks": [
                ("lead", "The <b>Inspector</b> (right sidebar) displays and edits every component attached to the currently selected <code>GameObject</code>. All edits capture pre-edit undo snapshots and immediately mark the scene dirty (<code>*</code>)."),
                ("table",
                 ["Section", "Editable Properties", "Practical Usage"],
                 [
                     ["<b>Identity</b>", "<code>ID</code> (read-only), <code>Visible</code>, <code>Name</code>, <code>Tag</code>", "Tags such as <code>player</code>, <code>coin</code>, and <code>hazard</code> let C# scripts find entities via <code>Scene.FindByTag</code> or detect trigger types."],
                     ["<b>Transform</b>", "<code>Position</code> (X,Y,Z), <code>Rotation</code> (Euler deg), <code>Scale</code> (X,Y,Z), <code>Reset Transform</code>", "Drag sliders commit <b>one</b> undo entry per drag. Honors grid/angle snapping when enabled."],
                     ["<b>Mesh</b>", "Primitive selector (<code>None</code>, <code>Cube</code>, <code>Plane</code>, <code>Sphere</code>, <code>Cylinder</code>, <code>Pyramid</code>) or imported OBJ", "Set to <code>None</code> for invisible managers, lights, or pure trigger volumes."],
                     ["<b>PBR Material</b>", "<code>Color</code> (albedo), <code>usePBR</code>, <code>metallic</code>, <code>roughness</code>, <code>ao</code>, <code>emissiveColor</code>, <code>emissiveIntensity</code>, <code>alpha</code>, <code>transparent</code>, map slots (<code>albedoMap</code>, <code>normalMap</code>, <code>metallicMap</code>, <code>roughnessMap</code>)", "Controls surface look under the Cook-Torrance GGX PBR shader. Built-in textures include <code>white</code>, <code>checker</code>, <code>grid</code>, <code>metal_brushed</code>, <code>stone</code>, and <code>flat_normal</code>."],
                     ["<b>Light</b>", "<code>enabled</code>, <code>type</code> (<code>Directional</code> / <code>Point</code>), <code>color</code>, <code>intensity</code>, <code>range</code>, <code>direction</code>", "Place one <code>Directional</code> sun light plus up to 8 active <code>Point</code> lights (excess reported in Profiler)."],
                     ["<b>Physics</b>", "<code>enabled</code>, <code>type</code> (<code>Static</code>/<code>Dynamic</code>/<code>Kinematic</code>), <code>shape</code> (<code>Box</code>/<code>Sphere</code>/<code>Capsule</code>), <code>mass</code>, <code>gravityScale</code>, <code>restitution</code>, <code>friction</code>, <code>isTrigger</code>, <code>isCharacterController</code>, <code>radius</code>, <code>height</code>, layer readout", "Enable on floors (<code>Static</code>), players (<code>Dynamic</code>), patrolling hazards (<code>Kinematic</code>), and pickups (<code>isTrigger</code>)."],
                     ["<b>Audio Source</b>", "<code>enabled</code>, <code>clipName</code>, <code>volume</code>, <code>pitch</code>, <code>loop</code>, <code>playOnStart</code>, <code>Preview</code> button", "Attach built-in tones (<code>click</code>, <code>jump</code>, <code>coin</code>, <code>hit</code>, <code>win</code>, <code>lose</code>) or dropped <code>.wav</code> clips."],
                     ["<b>C# Scripts</b>", "Attach/remove scripts, enable checkbox, live editable <code>[SerializeField]</code> fields (<code>float</code>, <code>int</code>, <code>bool</code>, <code>string</code>, <code>Vec3</code>)", "Fields sync automatically with the managed assembly and survive hot-reloads and <code>HORIZON_SCENE 2</code> saves."],
                 ],
                 [0.16, 0.44, 0.40]),
                ("callout", "NOTE", "<b>Camera Component:</b> Horizon Studio uses a single built-in <code>Camera</code> managed by <code>Engine</code> (toggle <code>Persp</code>/<code>Ortho</code> in the toolbar) rather than a separate attachable Camera component in the Inspector."),
            ],
        },
        {
            "num": 11,
            "key": "ch11",
            "title": "Viewport Navigation and Manipulation",
            "blocks": [
                ("lead", "Navigating smoothly in 3D space, picking objects directly, and transforming selections cleanly are the core daily skills in Horizon Studio. Below is the complete <b>v0.32.0 viewport interaction system</b>."),
                ("h2", "11.1 Viewport Camera Controls"),
                ("p", "Hovering the mouse over the 3D viewport <b>never</b> rotates the camera. Camera navigation uses explicit button-held gestures managed by the <code>ViewportInteractionMode</code> priority state machine:"),
                ("table",
                 ["Input", "Behaviour", "Implementation"],
                 [
                     ["<code>RMB + drag</code>", "Camera orbit around pivot (clamped <code>[-89°, +89°]</code>, never flips)", "<code>Camera::orbit()</code>"],
                     ["<code>MMB + drag</code>", "Camera pan along view plane (scaled with distance)", "<code>Camera::pan()</code>"],
                     ["<code>Mouse wheel</code>", "Smooth exponential zoom toward/away from pivot (or <code>orthoSize</code> in Ortho)", "<code>Camera::zoomToPivot()</code>"],
                     ["<code>F</code>", "Focus selected object bounds (falls back to scene bounds when nothing selected)", "<code>Camera::focusOnBounds()</code>"],
                     ["<code>Home</code>", "Reset scene view to default camera pose", "<code>Camera::resetSceneView()</code>"],
                     ["<code>Left-click object</code>", "Select visible object via ray picking (empty space clears selection)", "<code>pickSceneEntity()</code>"],
                     ["<code>Ctrl + left-click</code>", "Toggle object in multi-selection (synchronized with Hierarchy &amp; Inspector)", "<code>Editor::applyViewportSelection()</code>"],
                     ["<code>Escape</code>", "Cancel active transformation (restores pre-drag transforms without undo entry)", "<code>cancelTransaction()</code>"],
                 ],
                 [0.24, 0.50, 0.26]),
                ("p", "An optional legacy free-fly mode remains accessible via <b><code>Tab</code></b> (using <code>WASD</code>/<code>EQ</code> + mouse capture). Configurable orbit, pan, zoom sensitivities and zoom distance limits protect against sudden jumps or camera flipping."),
                ("h2", "11.2 Ray-Based Object Picking"),
                ("p", "When you left-click in <code>Scene View</code> (outside any gizmo handle), Horizon converts the cursor position into normalized device coordinates (NDC) and unprojects an exact world-space ray using Gauss-Jordan 4×4 matrix inversion—supporting both <b>Perspective</b> and <b>Orthographic</b> projections and resized/offset viewports."),
                ("ul", [
                    "<b>Broadphase &amp; Exact Hit Test:</b> Each visible entity's transformed world-AABB filters candidates, followed by double-sided <b>Möller–Trumbore</b> ray-vs-triangle intersection against the actual scene mesh geometry.",
                    "<b>Meshless Lights:</b> Enabled lights without meshes expose a selectable <code>0.35 m</code> proxy sphere so directional and point lights remain easy to click.",
                    "<b>Selection Safety:</b> Gizmo handles always take priority over object picking. Hidden and destroyed entities are ignored, and deleting an entity prunes it automatically from selection.",
                ]),
                ("h2", "11.3 Interactive 3D Transform Gizmos (Move, Rotate, Scale)"),
                ("p", "Switch tools from the viewport toolbar: <b><code>Select</code></b>, <b><code>Move</code></b>, <b><code>Rotate</code></b>, and <b><code>Scale</code></b>. Gizmos render on top with depth testing disabled, scale dynamically with camera distance, brighten on hover, and highlight the active axis in warm gold:"),
                ("ul", [
                    "<b>Move Tool:</b> Red (X), green (Y), and blue (Z) shafts with 4-fin arrowhead cones. Dragging an axis constrains translation cleanly along that axis.",
                    "<b>Rotate Tool:</b> Full <b>48-segment</b> red (X), green (Y), and blue (Z) 3D rotation rings using ring-tangent projection math for smooth continuous rotation.",
                    "<b>Scale Tool:</b> X/Y/Z shafts with 3D end-cube handles plus an <b>Antique Brass center Uniform scale handle</b> (or hold <b><code>Shift</code></b> while dragging). Scale is clamped safely to <code>&gt;= 0.05</code>.",
                    "<b>Local vs. Global Modes:</b> The toolbar toggle aligns both the rendered gizmo axes and drag math to world coordinates (<b>Global</b>) or the selected object's rotation (<b>Local</b>).",
                    "<b>Snapping (<code>Snap</code> &amp; <code>SnapCfg</code>):</b> Optional configurable increments persisted in <code>editor_layout.ini</code>. Defaults: <b>Translation <code>0.5</code> units</b>, <b>Rotation <code>15°</code></b>, <b>Scale <code>0.1</code></b>.",
                ]),
                ("h2", "11.4 Multi-Object Transforms, Priority &amp; Undo/Redo"),
                ("ul", [
                    "<b>Interaction Priority:</b> Strict state machine order — <code>GizmoDrag</code> &gt; <code>CameraOrbit</code>/<code>CameraPan</code> &gt; <code>ObjectPick</code> &gt; Editor UI. Releasing the mouse button finishes the drag cleanly even if the cursor leaves the viewport.",
                    "<b>Multi-Object Support:</b> Dragging a gizmo transforms all currently selected entities together and commits exactly <b>one</b> <code>EditorHistory</code> undo entry upon mouse release. Pressing <b><code>Escape</code></b> mid-drag restores every object's original transform without recording an undo entry.",
                    "<b>Keyboard Safety:</b> Shortcuts (<code>Ctrl+S</code>, <code>Ctrl+Z</code>, <code>Ctrl+Y</code>, <code>Ctrl+D</code>, <code>Delete</code>, <code>F</code>, <code>Home</code>, <code>F5</code>, <code>Escape</code>) respect <code>ImGui::GetIO().WantCaptureKeyboard || WantTextInput</code> so typing inside Inspector or search boxes never triggers accidental viewport commands.",
                ]),
                ("callout", "NOTE", "<code>EditorHistory</code> retains up to 48 full-world snapshots per session. Since v0.37.0, reusable <code>.hmat</code> edits attach a <code>MaterialUndoPatch</code> sidecar so Undo and Redo restore <b>World</b>, <b>AssetManager cache</b>, live FBO preview, and the <b>.hmat file on disk</b> together. Viewport math, ray picking, gizmo hit-testing, snapping, cancel transactions, and priority rules are verified headlessly in <code>ViewportInteractionTest</code>."),
            ],
        },
    ],
}
