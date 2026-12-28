# Rendering & Physics Guide (v0.34.0)

## Rendering (`OpenGL 3.3 Core`)

- **Cook-Torrance GGX PBR shader:** Fresnel-Schlick, GGX NDF, Smith geometry, tangent-free screen-space `dFdx/dFdy` normal mapping, metallic/roughness/AO, emissive, and hemisphere environment irradiance.
- **Hardened Texture Pipeline (`TextureLoader` / `GpuTexture`):**
  - Decoders for `.bmp` (24/32-bit uncompressed), `.tga` (24/32-bit uncompressed & RLE), `.ppm` (P6 binary), plus **`.png` and `.jpg`/`.jpeg`** via vendored single-header **`stb_image.h`** (MIT OR Unlicense), and built-in procedural textures (`white`, `checker`, `grid`, `metal_brushed`, `stone`, `flat_normal`).
  - Safety hardening: `kMaxTextureDim = 8192`, `kMaxDecodedBytes = 128 MB`, pre-decode `stbi_info_from_memory` bounds check, integer overflow checks, BMP `dibSize`/`pixelOffset`/`BI_BITFIELDS`/`INT32_MIN` guards, TGA horizontal-origin (`desc & 0x10`) fix, strict TGA RLE incomplete/bounds rejection, and PPM payload validation.
  - **Generation-based GPU cache invalidation:** Reimporting or replacing a texture bumps `TextureData::generation`, triggering `Renderer` to re-upload without stale GPU state. Deleting a texture calls `invalidateTexture()`. Asset Browser thumbnails reuse the exact same cache via `Renderer::getPreviewTextureId()`.
- **Model Importing (`ObjLoader` / `GltfLoader`):**
  - Supports **OBJ**, **glTF 2.0** (`.gltf` + `.bin`), and **GLB** binary models (via vendored MIT **`cgltf.h`**) preserving geometry, normals, UVs, PBR metallic-roughness factors, multi-mesh hierarchies, and dependency tracking.
- **Framebuffer Safety:** Validates dimensions (`<= 8192`), `glGenFramebuffers == 0`, incomplete framebuffer status (logged to Console), and guards `bind()` on uninitialized FBOs.
- **Directional Shadow Mapping:** Depth-only FBO shadow pass (`1024×1024` Medium, `2048×2048` High, disabled on Low) centered on the camera forward view with texel snapping to reduce shimmering, 3×3 PCF soft sampling, and slope-scaled bias.
- **Point Lights:** Capped at **8 active point lights** (`GraphicsSettings::maxPointLights`). Excess enabled point lights are tracked in `RenderStats::droppedPointLights` and surfaced in the Profiler tab instead of silently disappearing.
- **Skybox & Tone Mapping:** Procedural gradient skybox with directional sun disc, ACES filmic tone mapping, and sRGB gamma correction.
- **Soft Glow (Honest Limitation):** The optional `Soft Glow` toggle applies a single-pass bright-threshold lift in the PBR fragment shader. It is **not** a multi-pass HDR separable Gaussian blur bloom pipeline.
- **Transparency:** Opaque objects rendered first, followed by back-to-front sorted transparent objects with alpha blending.
- **Quality Presets:** `Low` (unlit fast path for integrated GPUs), `Medium` (PBR + 1K shadows + 4 point lights), `High` (PBR + 2K shadows + 8 point lights + soft glow).

## Physics & Gameplay

- **Spatial-Hash Grid Broadphase:** Replaces unrestricted all-pairs collision checks with a lightweight uniform spatial-hash grid (`PhysicsWorld::setBroadphaseCellSize`, default `4.0`). Deduplicates candidate pairs via sorted packed keys and routes oversized objects (>64 cells) through a safe fallback list.
- **Physics Profiling (`PhysicsStats`):** Exposes `totalBodies`, `broadphaseCandidatePairs`, `allPairsBaseline`, `narrowphaseTests`, `collisionsDetected`, and `stepTimeMs` in the Editor Profiler tab.
- **Collider Shapes:** `Box` (axis-aligned AABB), `Sphere`, and `Capsule` with pairwise narrowphase detection and MTV impulse resolution (including improved Capsule-vs-Box closest-point checks).
- **OBB Limitation:** Rotated oriented boxes (OBB) are **not** implemented in v0.31. `Box` colliders remain axis-aligned bounding boxes (AABB).
- **Collision Layers & Masks:** 32-bit `layer` and `mask` filtering on both simulation pairs and ray/overlap queries.
- **Exact Shape Queries:**
  - `PhysicsWorld::raycast()` — Exact tests for `Box`, `Sphere`, and `Capsule` (cylinder shaft + top/bottom hemisphere caps).
  - `PhysicsWorld::overlapSphere()` — Exact shape-specific distance tests for `Sphere`, `Capsule`, and `Box` (no AABB approximation for round colliders).
- **Input Mapping (`InputMap`):** Named actions (`MoveForward`, `MoveBackward`, `MoveLeft`, `MoveRight`, `Jump`, `Pause`, `Restart`, `Interact`) and axis evaluation.
- **Prefabs (`Prefab`):** Reusable `.hprefab` save/spawn preserving transforms, PBR materials, textures, lights, physics, audio, and C# scripts.
- **Audio Channels (`AudioEngine`):** Independent `SFX`, `Music`, and `UI` channel volumes and mute flags layered under master volume.
