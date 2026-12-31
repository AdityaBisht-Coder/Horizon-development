# Horizon Engine — Memory Optimisation Report (`v0.37.5`)

This document tracks the **verified** memory optimisations implemented in `v0.37.4` and honestly documents remaining bottlenecks measured during the `v0.37.5` 1920×1080 benchmarks on `Intel(R) Arc(TM) 130T GPU (8GB)`.

## Optimisations Implemented in `v0.37.4`

1. **Lazy `Mesh::vertices` Position Stream (`Mesh.hpp` / `Mesh.cpp`)**
   - Previously, every interleaved glTF/OBJ mesh eagerly allocated a duplicate `std::vector<float>` of `(px, py, pz)` positions (`12 bytes/vert`) alongside `std::vector<Vertex>` (`32 bytes/vert`).
   - Making `vertices` `mutable` and populating it lazily inside `getVertices()` removes **27.3% of CPU mesh memory** across all imported meshes (`12 bytes/vert` saved — e.g., ~`15 MB` saved on `pine_tree.glb`, ~`95 MB` on `emd_gp7_western_pacific_713.glb`).
   - Verified in `AudioAndMemoryV374Test`.

2. **Eliminated Duplicate `AudioClip::wavBytes` Buffers (`AudioEngine.cpp`)**
   - Previously, every loaded WAV clip kept both decoded `std::vector<std::int16_t> samples` AND an identical full-file `std::vector<std::uint8_t> wavBytes` buffer for WinMM `PlaySoundA`.
   - Loaded WAV/MP3 files now store only PCM `samples` (~**50% lower CPU memory** per loaded clip). Tiny built-in synthesized tones retain `wavBytes` solely for legacy `AudioTest` compatibility.
   - `unloadClip()` and `clearClips()` detach active voices and free memory immediately.

3. **Safe CPU Texture Pixel Release After GPU Upload (`Texture.hpp` / `Renderer.cpp` / `AssetManager.cpp`)**
   - Disk-backed textures (`sourcePath` non-empty) call `TextureData::releaseCpuPixels()` immediately after successful `GpuTexture::upload()`, freeing duplicate `RGBA8` CPU buffers while retaining metadata (`width`, `height`, `channels`, `generation`, `cpuPixelsReleased`).
   - `Renderer::resolveTextureId()` preserves GPU cache entries whose CPU pixels were intentionally released.
   - Procedural textures and derived in-memory channel splits remain untouched.

## Honest Before/After Measurement (1920×1080, Intel Arc 130T)

| Metric | `v0.37.1` Baseline (`Basic_5Assets`) | `v0.37.5` (`Basic_5Assets`) | Why It Changed |
| :--- | :---: | :---: | :--- |
| `little_shop.glb` textures rendered | `0 / 14` (broken SpecGloss!) | **`11 / 11` (fixed!)** | Restoring SpecGloss diffuse + gloss→roughness + AO maps added real 2K GPU textures. |
| Est. Mesh VRAM (`meshMB`) | `7.56 MB` | `7.56 MB` | Same geometry uploaded to VBO (`glDrawArrays`). |
| Est. Texture VRAM (`texMB`) | `236.42 MB` | **`407.08 MB`** | **Higher** because `little_shop.glb`'s 11 restored 2K diffuse + 11 `#rough_from_gloss` + AO maps are now genuinely loaded and rendered on GPU. |
| Process Working Set (`procMB`) | `929.25 MB` | **`1,211.75 MB`** | **Higher** overall for the 5-asset scene despite per-mesh/per-audio savings, driven by the newly restored `little_shop.glb` 2K textures + Intel OpenGL driver staging/mipmap memory + 4-channel RGBA8 storage of 1-channel `#rough`/`#metal` maps. |

## Remaining Memory Optimisation Opportunities (Post-`v0.37.5`)
1. **Store `#rough`, `#metal`, `#rough_from_gloss` channel splits as `GL_R8` (1 byte/px) instead of `GL_RGBA8` (4 bytes/px)** — immediately cuts split-texture VRAM & staging RAM by **4×**.
2. **Cache parsed `GltfImportData` in `AssetManager`** so placing 4 wheels or 8 trees does not re-parse the GLB file or re-decode PNGs multiple times (also slashes `openMs` dramatically).
3. **Avoid re-scanning/loading raw `assets/imported/*_img*.png` separately from GLB references** inside `importProjectAssets()` (reduces double texture residency on project reopen).
4. **Add indexed rendering (`EBO` / `glDrawElements`)** to eliminate vertex duplication inside GPU VBOs (typically **2×–4×** smaller mesh VRAM).
5. **Resize/compress large Sketchfab 2K textures to 1K or BC/DXT/ASTC** where appropriate for low-VRAM integrated GPUs.
