# Horizon Engine — Asset Pipeline Guide (`v0.37.5`)

This guide documents the **actual implemented** asset pipeline in Horizon Engine `v0.37.5`.

## Supported Asset Formats

| Category | Extensions | Loader / Backend | Notes |
| :--- | :--- | :--- | :--- |
| 3D Models | `.glb`, `.gltf` | `GltfLoader` (`cgltf`) | Preserves node hierarchies, empty transform parent nodes, explicit `node->matrix` decomposition (matching `Mat4::fromTRS = T * Rz * Ry * Rx * S`), negative & non-uniform scales, and multi-primitive groups. |
| 3D Models | `.obj` | `ObjLoader` | Static single-mesh geometry. |
| Textures | `.png`, `.jpg`, `.jpeg` | `TextureLoader` (`stb_image`) | Embedded GLB bufferView/data URI or external files. |
| Textures | `.bmp`, `.tga`, `.ppm` | `TextureLoader` (built-in) | 24/32-bit BMP, uncompressed/RLE TGA, binary P6 PPM. |
| Environment / HDR | `.hdr` | `TextureLoader` (`stb_image` `STBI_ONLY_HDR`) | Radiance RGBE `.hdr` decoded and ACES-tonemapped to `RGBA8` for OpenGL 3.3 Core equirectangular skybox & metallic reflection sampling. |
| Audio | `.wav` | `AudioEngine` (built-in PCM parser) | 8/16-bit PCM mono/stereo. |
| Audio | `.mp3`, `.m4a`, `.aac`, `.wma`, `.flac` | `AudioEngine` (Windows Media Foundation) | Decoded to 16-bit PCM on Windows 10/11; explicit error on non-Windows. |
| Engine Assets | `.hmat`, `.hscene`, `.hprefab`, `.hproj`, `.hreg` | Native serializers | Atomic temp-file replacement (`MoveFileExW` on Windows). |

## Unsupported Formats & Offline Workflows

### OpenEXR (`.exr`)
Horizon Engine does **not** include a native OpenEXR decoder (avoiding heavy external dependencies and keeping integrated-GPU memory usage low). Files such as `qwantani_dusk_2_puresky_2k.exr` and `toposcope_sunset_2k.exr` (`PIZ`-compressed 32-bit float OpenEXR) must be converted to Radiance `.hdr` (or `.png` for diffuse/normal maps) offline before importing:

- **Blender:** Open Image Editor → open `.exr` → *Image → Save As* → **Radiance HDR (`.hdr`)** (for skies) or **PNG (`.png`)** (for normal/roughness maps).
- **ffmpeg:** `ffmpeg -i input.exr output.hdr`
- **ImageMagick / OpenImageIO:** `oiiotool input.exr -o output.hdr`

### Blender Archives (`.blend` / `.blend.zip`)
Horizon Engine does **not** load `.blend` or `.zip` files directly.

**Recommended Blender-to-Horizon Workflow:**
1. Extract `.blend.zip` archives to a working folder.
2. Convert any `.exr` normal/roughness maps to `.png` (linear/non-color).
3. In Blender: ensure mesh transforms are applied (`Ctrl+A` → Scale/Rotation) and materials use **Principled BSDF** (metallic-roughness workflow, avoiding legacy spec-gloss).
4. Pack textures or reference `.png`/`.jpg` textures and export via **File → Export → glTF 2.0 (`.glb`)**:
   - Format: `glTF Binary (.glb)`
   - Include: `Selected Objects` (or scene)
   - Transform: `+Y Up`
   - Materials: `Export`
5. For multi-part vehicles, export wheels and steering pivots as separate named child nodes (or separate `.glb` files) with their local origin centered on the axle/pivot.

## GLB Material Support (`v0.37.2+`)
- **`pbrMetallicRoughness`:** Base color factor (converted linear → sRGB to match Horizon's Material/Inspector), metallic factor, roughness factor, `baseColorTexture`, `normalTexture`, and `metallicRoughnessTexture` (auto-split into `#metal` Blue and `#rough` Green textures).
- **`KHR_materials_pbrSpecularGlossiness`:** Automatically converted to metallic-roughness (`diffuseFactor`/`diffuseTexture` → base color/albedo, `1 - glossiness` → roughness, glossiness alpha split to `#rough_from_gloss`), emitting an explicit console warning for every converted material.
- **Alpha Modes:** `OPAQUE`, `MASK` (`alphaCutoff` with `discard` in **both** main PBR and shadow map passes), and `BLEND` (textured alpha sorted back-to-front).
- **`doubleSided`:** Per-material backface culling disable with `gl_FrontFacing` normal flipping.
- **`emissiveTexture` & `occlusionTexture`:** Bound to texture units 5 and 6 in `pbrFrag`.
- **Non-triangle primitives:** Skipped safely with a diagnostic warning.

## Environment Skybox & Reflection Pipeline (`v0.37.5`)
Set `GraphicsSettings::skyboxTexture` to any loaded `.hdr`, `.png`, or `.jpg` equirectangular texture key (and tune `skyboxIntensity`).
- **What IS implemented:** Real 3D camera-ray equirectangular skybox rendering (`uInvViewRotProj`) + single-map reflection sampling in `pbrFrag` along `reflect(-V, N)` weighted by roughness & metallic.
- **What is NOT implemented:** Multi-mip prefiltered GGX specular cubemap convolution or spherical-harmonics irradiance baking (full split-sum IBL).
