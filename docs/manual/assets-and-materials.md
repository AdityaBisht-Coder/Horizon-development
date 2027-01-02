# Assets, Importing & PBR Materials

[← Viewport & Gizmos](viewport-and-gizmos.md) · [Docs Index](../index.md) · Next: [Projects & Export](projects-and-export.md)

## 3-Pane Asset Browser

- **Left:** Project folder tree with `+ Create Folder`.
- **Center:** **Grid / List** view (persisted in `editor_layout.ini`), live search, type filter (`Models`, `Textures`, `Audio`, `Scenes`, `Prefabs`, `Scripts`), sort (`Name`/`Type`/`Size`), right-click context menu (`Spawn / Open`, `Reimport`, `Rename...`, `Delete...`), duplicate content-hash badges, and missing dependency warnings.
- **Right:** **Info & Preview** pane displaying real OpenGL texture thumbnails (`Renderer::getPreviewTextureId()`), interactive 3D wireframe orbit model preview (drag to orbit, scroll to zoom, `Reset View`), and audio preview playback.

## Supported Import Formats

| Type | Extensions | Backend / Notes |
| --- | --- | --- |
| **3D Models** | `.obj`, `.gltf`, `.glb` | `ObjLoader` & `GltfLoader` (`external/cgltf/cgltf.h`). Preserves geometry, normals, UVs, PBR metallic-roughness factors, `KHR_materials_pbrSpecularGlossiness`, `alphaMode`/`alphaCutoff`/`doubleSided`, node hierarchies (`node->matrix` decomposed to match `Mat4::fromTRS`), and embedded PNG/JPEG/BMP/TGA textures. |
| **Textures** | `.png`, `.jpg`/`.jpeg`, `.bmp`, `.tga`, `.ppm`, `.hdr` | `stb_image.h` (`8192×8192` / `128 MB` pre-decode caps) + hardened BMP/TGA/PPM decoders + Radiance `.hdr` equirectangular skyboxes (`STBI_ONLY_HDR`, ACES tonemapped to `RGBA8`). Built-in textures: `white`, `checker`, `grid`, `metal_brushed`, `stone`, `flat_normal`. |
| **Materials** | `.hmat` (`HORIZON_MATERIAL 1`) | Reusable PBR material assets (see below). |
| **Audio** | `.wav`, `.mp3`, `.m4a`, `.aac`, `.wma`, `.flac` | Built-in PCM `.wav` parser + Windows Media Foundation on Win32 (`.ogg` not supported). |
| **Horizon Files** | `.hproj`, `.hscene`, `.hprefab`, `.hreg`, `.dll` | Atomic project, scene, prefab, asset registry v2, and compiled C# script assemblies. |

> **Not implemented:** `.fbx` importing, `.exr` decoding, `.ogg` audio decoding, and GPU texture compression (BCn/KTX2).

## Drag-and-Drop into Viewport

Drag models, textures, prefabs, or scenes directly from the Asset Browser onto the **Scene Viewport**:
- Multi-mesh glTF/GLB assets preserve node hierarchies, transforms, and PBR materials.
- Spawns and texture assignments record undo snapshots and mark the scene dirty.

## Materials Tab & `.hmat` PBR Workflow

The **Materials** tab authors reusable **`HORIZON_MATERIAL 1`** (`.hmat`) files (`include/horizon/Scene/MaterialAsset.hpp`):
- Surface properties: `baseColor`, `metallic`, `roughness`, `ao`, `alpha`, `transparent`, `unlit`, `usePBR`.
- Emission: `emissionEnabled`, `emissionColor`, `emissionIntensity`.
- Texture slots: `albedoMap`, `normalMap`, `metallicMap`, `roughnessMap` (plus UV scale/offset, filter mode `Linear`/`Nearest`, wrap mode `Repeat`/`ClampToEdge`).
- **Live FBO Preview:** Isolated OpenGL 3.3 Core preview supporting Sphere, Cube, and Plane shapes.
- **Synced Editing & Undo/Redo:** Editing a `.hmat` propagates live to referencing objects in `World`, updates `AssetManager`, and tracks `MaterialUndoPatch` entries across `Ctrl+Z` / `Ctrl+Y`.

*(Note: `Material` also holds `emissiveMap` and `occlusionMap` for glTF imports and `.hscene` v2 serialization, while `.hmat` currently serializes the 4 core slots above.)*
