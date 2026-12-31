# Horizon Engine v0.37.2 — Test & Verification Report

**Release Focus:** GLB Importer Hierarchy Transforms, Material Compatibility, Alpha Rendering & Scene Serialization  
**Branch:** `media/horizon-official-trailer`  
**Date:** 2026-12-28  
**Previous Version:** `0.37.1`  

## Summary of Changes

1. **Exact GLB Node Transform & Hierarchy Preservation (`GltfLoader.hpp` / `GltfLoader.cpp`)**
   - Added `decomposeMatrixToHorizonTRS()` matching Horizon's exact `Mat4::fromTRS = T * Rz * Ry * Rx * S` convention (including orthonormalization, gimbal-lock handling, and negative-scale reflections).
   - Replaced raw `has_translation/has_rotation/has_scale` extraction with `cgltf_node_transform_local()` + matrix decomposition so explicit `node->matrix` entries and TRS nodes both work consistently without double-application.
   - Preserved all non-mesh empty ancestor transform nodes (`mesh == nullptr`, `hasMesh() == false`) so Sketchfab root Z-up → Y-up and unit-scale transforms remain intact.
   - For multi-primitive nodes (`primitives_count > 1`), emits one transform group parent node and attaches each primitive child with identity local TRS.
   - Added non-fatal diagnostics for skipped non-triangle primitives and unsupported required extensions.
   - Converted glTF linear `baseColorFactor` and `emissiveFactor` to sRGB on import to match Horizon's Material/Inspector convention.

2. **Material Compatibility & Alpha Rendering (`Material.hpp`, `AssetManager.cpp`, `SceneSerializer.cpp`, `Renderer.cpp`, `Editor.cpp`)**
   - Added `AlphaMode` (`Opaque`, `Mask`, `Blend`), `alphaCutoff`, `doubleSided`, `emissiveMap`, `occlusionMap`, and `occlusionStrength` to `Material` and optional v2 scene serialization (`ALPHA_STATE`, `EXTRA_TEXTURES` — 100% backward compatible with existing scenes).
   - Implemented `KHR_materials_pbrSpecularGlossiness` conversion (diffuse factor/texture, metallic heuristic, glossiness → roughness inversion with `#rough_from_gloss` channel split) and explicit conversion warnings.
   - Extracted and bound `uEmissiveMap` (unit 5) and `uOcclusionMap` (unit 6) in `Renderer.cpp`.
   - Implemented `alphaMode == Mask` `discard` in **both** the main PBR fragment shader and the **shadow map pass** (fixing black leaf-card squares and enabling needle-shaped tree shadows).
   - Implemented textured alpha output (`uAlpha * albedoSample.a`) for `BLEND` materials and per-object `doubleSided` backface culling disable (with double-sided normal flipping via `gl_FrontFacing`).
   - Added safe zero-length tangent guard in `perturbNormal()` before `normalize()`/`inversesqrt()`.
   - Updated `Editor::spawnAssetIntoScene()` to spawn empty transform nodes and copy all new material fields.

3. **Version Updates**
   - `include/horizon/Core/Version.hpp`: `0.37.2`
   - `CMakeLists.txt`: `project(HorizonEngine VERSION 0.37.2 ...)` + new `GltfV372Test` target
   - Updated `ProjectOpenHotfixTest.cpp` and `StabilityV37Test.cpp` to assert against active `horizon::kVersionString` instead of hardcoded patch string.

## Build & Test Results

- **Release (`build\release`):** Built cleanly with **0 MSVC `/W4` warnings**.
  - First full run (`task-2549`): 19/20 passed; `GltfV372Test` reported 6 test-assertion mismatches (AABB corner expansion vs exact vertex bounds on 4 rotated models, checking `nodes[0]` empty parent on `pine_tree_01.glb`, and counting 3 genuinely untextured primitives in `little_shop.glb`).
  - After updating those test assertions to transform actual mesh vertices and check exact `min`/`max` bounds: `GltfV372Test` passed **1/1 (12.28 sec)** — verifying **all 16 real GLB files** in `Game assets/` match exact world vertex bounds (`≤ 0.05 m`), `american_house.glb` (`4/4` textured), `little_shop.glb` (`11/11` textured primitives that contain `diffuseTexture`), and `pine_tree_01.glb` (`alphaMode=MASK`, `doubleSided=true`).
- **Debug (`build\development`):** Built cleanly with **0 MSVC `/W4` warnings**.
  - **CTest: 20/20 passed (100%)** in **56.49 sec** (`GltfV372Test`: 50.77 sec).

## Real Visual Verification (1920×1080, Intel Arc 130T, OpenGL 3.3 Core)
- [v372_hierarchy_fixed.png](assets/horizon_drive_audit/v372_hierarchy_fixed.png) — `Car.glb`, `audi_tt_wheel.glb` (0.20×), `pine_tree_01.glb`, `bone_rock_collection_1.glb`, and `little_shop.glb` spawned via exact Editor hierarchy logic.
- [v372_tree_shop_fixed.png](assets/horizon_drive_audit/v372_tree_shop_fixed.png) — Close-up proving crisp double-sided alpha-cutout pine needles, alpha-cutout needle shadows, and fully textured right-side-up `little_shop.glb` (`ПРОДУКТЫ` sign, corrugated roof, transparent windows).

## Known Limitations Deferred to v0.37.3–v0.37.5
- No animation / skinning system yet (`v0.37.3`).
- No C# camera / input-axis / hierarchy APIs yet (`v0.37.3`).
- Audio remains WinMM `PlaySoundA` (`v0.37.4`).
- High CPU RAM usage from retained textures & non-indexed meshes (`v0.37.4`).
- No HDR/EXR environment skybox yet (`v0.37.5`).
