# Rendering & Physics Guide (v0.30.0)

## Rendering (`OpenGL 3.3 Core`)

- **Cook-Torrance GGX PBR shader:** Fresnel-Schlick, GGX NDF, Smith geometry, tangent-free screen-space `dFdx/dFdy` normal mapping, metallic/roughness/AO, emissive, and hemisphere environment irradiance.
- **Texture Pipeline (`TextureLoader` / `GpuTexture`):** Zero-dependency decoders for `.bmp` (24/32-bit), `.tga` (24/32-bit uncompressed & RLE), and `.ppm` (P6 binary), plus built-in procedural textures (`white`, `checker`, `grid`, `metal_brushed`, `stone`, `flat_normal`).
- **Directional Shadow Mapping:** Real depth-only FBO shadow pass (`1024×1024` Medium, `2048×2048` High, disabled on Low) with 3×3 PCF soft sampling and slope-scaled bias.
- **Skybox & Post:** Procedural gradient skybox with directional sun disc, ACES filmic tone mapping, sRGB gamma correction, and optional lightweight bright-pass bloom.
- **Transparency:** Opaque objects rendered first, followed by back-to-front sorted transparent objects with alpha blending.
- **Quality Presets:** `Low` (unlit fast path for integrated GPUs), `Medium` (PBR + 1K shadows + 4 point lights), `High` (PBR + 2K shadows + 8 point lights + bloom).

## Physics & Gameplay

- **Collider Shapes:** `Box` (AABB), `Sphere`, and `Capsule` with full pairwise narrowphase detection and MTV impulse resolution.
- **Collision Layers & Masks:** 32-bit `layer` and `mask` filtering on both simulation pairs and ray/overlap queries.
- **Queries:** `PhysicsWorld::raycast()` (Box & Sphere exact, Capsule via bounds) and `PhysicsWorld::overlapSphere()`.
- **Input Mapping (`InputMap`):** Named actions (`MoveForward`, `MoveBackward`, `MoveLeft`, `MoveRight`, `Jump`, `Pause`, `Restart`, `Interact`) and axis evaluation.
- **Prefabs (`Prefab`):** Reusable `.hprefab` save/spawn preserving transforms, PBR materials, textures, lights, physics, audio, and C# scripts.
- **Audio Channels (`AudioEngine`):** Independent `SFX`, `Music`, and `UI` channel volumes and mute flags layered under master volume.
