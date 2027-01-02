# Tutorial 2: Importing GLB Models & Authoring PBR `.hmat` Materials

In this tutorial you will import a `.glb`, `.gltf`, or `.obj` 3D model into a Horizon Engine project, inspect it in the 3-pane Asset Browser, spawn it into a scene, and author a reusable `.hmat` (`HORIZON_MATERIAL 1`) PBR material with live previews.

**Prerequisites:** Any self-created or permissively licensed `.glb`/`.gltf`/`.obj` model and `.png`/`.jpg`/`.hdr` textures. Do not commit proprietary third-party assets to public repositories.

---

## Step 1: Open or Create a Project

Launch Horizon Studio and create an **Empty 3D (PBR)** project via **File → New Project...** (for example `Documents\Horizon Projects\MaterialLab`), or open an existing project:

```powershell
.\build\release\Horizon.exe --project path\to\YourProject.hproj
```

Horizon creates `assets/`, `scenes/`, `scripts/`, `prefabs/`, and an `asset_registry.hreg` (`HORIZON_ASSET_REGISTRY 2`).

---

## Step 2: Import Your Model and Textures

1. Copy your `.glb` (or `.gltf` + `.bin` + textures, or `.obj`) and any PBR texture maps into your project's `assets/models/` and `assets/textures/` folders.
2. In the **Asset Browser** (bottom drawer, `Ctrl+3`), select **Assets → Reimport Changed** if the files were added while the editor was open.
3. Verify the asset status in the right-hand **Info & Preview** pane:
   - Supported mesh formats: `.obj`, `.gltf`, `.glb` (via vendored `cgltf.h`).
   - Supported texture formats: `.png`, `.jpg`/`.jpeg`, `.bmp`, `.tga`, `.ppm`, `.hdr` (with `kMaxTextureDim = 8192` and `kMaxDecodedBytes = 128 MB` safety guards).
   - Check for any **missing dependency** warnings (for example a missing `.bin` buffer referenced by a `.gltf`).
4. Preview your model interactively by dragging to orbit and scrolling to zoom in the wireframe preview pane.

---

## Step 3: Spawn the Model into the Scene

1. Drag the `.glb`/`.gltf`/`.obj` asset from the Asset Browser directly onto the **Scene Viewport**.
2. Multi-mesh glTF/GLB assets preserve their **node hierarchy**, local transforms, and PBR metallic-roughness factors automatically.
3. Inspect the imported tree inside the **Hierarchy** panel (`Ctrl+1`). Use **`W`/`E`/`R`** (Move / Rotate / Scale) to position it, and **`F`** to frame it with the camera.
4. Notice that spawning records an undo transaction (`Ctrl+Z` / `Ctrl+Y`) and marks the scene dirty.

---

## Step 4: Create a Reusable `.hmat` PBR Material

1. Open the **Materials** tab inside the bottom drawer (`Ctrl+3`).
2. Create a new material asset (saved as `HORIZON_MATERIAL 1`, `.hmat`).
3. Configure its PBR properties while watching the live FBO material preview:
   - **Base color / albedo**, **metallic**, **roughness**, **emission**, **UV scale/offset**
   - Texture slots (4 supported slots): `albedoMap`, `normalMap`, `metallicMap`, `roughnessMap`
   - Texture sampling: filter mode (`TextureFilterMode`) and wrap mode (`TextureWrapMode`)
4. Save the `.hmat` asset.

---

## Step 5: Apply & Verify Textures Across Quality Presets

1. Select a mesh entity in the scene and assign your `.hmat` material (or drag a texture directly from the Asset Browser onto the object in the viewport).
2. Reimport a modified texture via **Assets → Reimport Changed** — `TextureData::generation` bumps automatically so the Renderer re-uploads the updated texture without stale GPU state.
3. Toggle quality presets to verify readability across hardware tiers:
   - **Low:** unlit fast path for low-end/integrated GPUs.
   - **Medium:** Cook-Torrance GGX PBR + `1024×1024` directional shadows + up to 4 point lights.
   - **High:** PBR + `2048×2048` directional shadows + up to 8 point lights + optional single-pass `Soft Glow` lift.

---

## Step 6: Keep Asset GUIDs Intact When Organizing

To reorganize folders later, rename or move assets **inside the Horizon Studio Asset Browser** (right-click → `Rename...`) rather than in File Explorer. `AssetManager::renameOrMoveAsset()` keeps each asset's stable FNV-1a GUID in `asset_registry.hreg` intact and migrates in-memory caches cleanly.

---

## Next Steps

- [Assets & Materials Manual](../manual/assets-and-materials.md)
- [Asset Registry v2 Architecture](../architecture/asset-registry-v2.md)
- [Tutorial 3: Audio Playback & Performance Profiling](03-audio-and-profiling.md)
