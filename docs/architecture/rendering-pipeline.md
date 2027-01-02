# Rendering Pipeline (`OpenGL 3.3 Core`)

[← Architecture Overview](overview.md) · [Docs Index](../index.md) · Next: [Physics & Jolt](physics-and-jolt.md)

## Status in `v0.39.2`

| Capability | Status |
| --- | --- |
| Cook-Torrance GGX PBR forward shader (`dFdx/dFdy` tangent-free normals) | **Implemented** |
| Single directional PCF shadow map (3×3, texel-snapped, slope-scaled bias) | **Implemented** |
| Up to 8 active point lights (`droppedPointLights` tracked honestly) | **Implemented** |
| Procedural skybox + `.hdr` equirectangular skybox & Fresnel env reflections | **Implemented** |
| GPU Instancing (`InstancedGroup`, per-instance transform & RGB tint, `MASK` shadow cutouts) | **Implemented** (`v0.38.0`, C++ runtime API; not yet serialized in `.hscene` v2) |
| Gribb–Hartmann 6-plane `Frustum` culling & Arvo oriented-AABB transforms | **Implemented** (`v0.38.0`) |
| Multi-level `LODGroup` with hysteresis, `lodBias`, and material overrides | **Implemented** (`v0.38.0`) |
| Atmospheric `FogSettings` (`None`/`Linear`/`Exp`/`Exp2`, height falloff, horizon blend) | **Implemented** (`v0.38.0`) |
| Alpha modes (`Opaque`, `Mask` + `alphaCutoff`, `Blend` back-to-front sorted) & `doubleSided` | **Implemented** (`v0.37.2`) |
| Soft Glow bright-threshold lift | **Limited** (single-pass lift inside PBR shader — **not** multi-pass Gaussian bloom) |
| Async non-blocking `GpuTimerRing` (`Shadow` & `Main`, `GL_TIME_ELAPSED`) | **Implemented** (`v0.36.0`) |
| Cascaded Shadow Maps (CSM), deferred HDR G-buffer, SSAO, SSR, EBO indexed meshes | **Planned** (not in core `Renderer.cpp`) |

## Texture & Model Pipeline Hardening

- **Textures (`Texture.hpp`):** `.png`, `.jpg`/`.jpeg` via vendored `stb_image.h`, Radiance `.hdr` via `STBI_ONLY_HDR` (ACES tonemapped to `RGBA8`), plus hardened `.bmp` (24/32-bit), `.tga` (24/32-bit & RLE), and `.ppm` (P6) decoders. Enforces `kMaxTextureDim = 8192`, `kMaxDecodedBytes = 128 MB`, and integer-overflow checks.
- **Generation-based GPU cache invalidation:** Reimporting a texture increments `TextureData::generation` so `Renderer` re-uploads without stale GPU handles. Disk-backed textures release CPU pixel buffers after upload via `releaseCpuPixels()`.
- **Models (`ObjLoader`, `GltfLoader`):** `.obj`, `.gltf`, and `.glb` preserving geometry, normals, UVs, PBR metallic-roughness factors, `KHR_materials_pbrSpecularGlossiness` conversion, emissive/occlusion maps (texture units 5 & 6), and node hierarchy matrix decomposition matching `Mat4::fromTRS`.
- **State Cache:** Tracks `redundantTexBindsSkipped` and `redundantVaoBindsSkipped` in `RenderStats`.

## Quality Presets (`GraphicsSettings`)

| Preset | Lighting / PBR | Shadows | Max Point Lights | Notes |
| --- | --- | --- | --- | --- |
| `Very Low` | Off | Off | 0 | `renderScale = 0.65`, reduced vegetation |
| `Low` | On / fast path | Off | — | Optimized for low-end integrated GPUs |
| `Medium` *(default)* | PBR | `1024×1024` PCF | 4 | Balanced default |
| `High` | PBR | `2048×2048` PCF | 8 | Enables Soft Glow |
| `Custom` | User-defined | User-defined | Up to 8 | Full manual tuning |

*(See `include/horizon/Renderer/GraphicsSettings.hpp` for exact field defaults.)*
