# Horizon Engine v0.37.5 — Final Integration & Release Report

**Milestone Range:** `v0.37.1` → `v0.37.2` → `v0.37.3` → `v0.37.4` → `v0.37.5`  
**Branch:** `media/horizon-official-trailer` (no commits, tags, pushes, or releases performed)  
**Date:** 2026-12-28  
**Final Readiness Verdict:** **`READY WITH MINOR LIMITATIONS`**

## Build & Automated Test Matrix (`v0.37.5`)

| Configuration | Compiler Warnings (`/W4`) | CTest Result | Total Time | Key New Suites |
| :--- | :---: | :---: | ---: | :--- |
| **Release** (`build\release`) | **0 warnings** | **23 / 23 (100%)** | **20.98 sec** | `GltfV372Test` (13.74s), `AnimationAndCameraV373Test` (1.41s), `AudioAndMemoryV374Test` (0.42s), `EnvV375Test` (0.16s) |
| **Debug** (`build\development`) | **0 warnings** | **23 / 23 (100%)** | **21.11 sec** | `GltfV372Test` (16.76s), `AnimationAndCameraV373Test` (0.80s), `AudioAndMemoryV374Test` (0.28s), `EnvV375Test` (0.09s) |

## Measured 1920×1080 OpenGL 3.3 Core Benchmarks (`Intel(R) Arc(TM) 130T GPU (8GB)`)

*60 timed frames after 15 warmup frames per scenario (`glFinish()` wall-clock timing + async `GL_TIME_ELAPSED` GPU pass queries).*

| Scenario (1920×1080) | Avg / Min / Max (ms) | FPS | GPU Total / Shadow / Main (ms) | Draw Calls | Triangles | Est. Mesh / Tex VRAM | Process RAM |
| :--- | :---: | ---: | :---: | ---: | ---: | :---: | ---: |
| `Combined_HDR_Sky` (`HorizonAssetImportTest` reopened: Car + 4 wheels + tree + shop + rocks + barriers + `.hdr` skybox) | 4.46 / 3.76 / 5.29 | **224.21** | 2.36 / 0.40 / 1.96 | 53 | 97,449 | 7.94 / 834.42 MB | 2,027.43 MB |
| `Basic_5Assets` (apples-to-apples vs `v0.37.1` — now with restored `little_shop` textures + alpha-cutout shadows) | 3.88 / 3.05 / 6.01 | **257.80** | 2.13 / 0.38 / 1.75 | 38 | 82,587 | 7.56 / 407.08 MB | 1,211.75 MB |
| `Vegetation_Heavy` (8× `pine_tree_01` + `photorealistic_bush` + `real_bush`) | 5.46 / 4.14 / 8.90 | **183.27** | 3.87 / 0.95 / 2.92 | 25 | 205,709 | 18.83 / 455.75 MB | 1,719.82 MB |
| `Building_And_Road` (`little_shop` + `road_barrier_collection` + `road_signs` [191 signs] + `small_rocks`) | 10.36 / 8.39 / 13.73 | **96.54** | 3.74 / 0.48 / 3.26 | 215 | 36,101 | 3.31 / 714.75 MB | 2,254.18 MB |

### Project Save / Close / Reopen (`HorizonAssetImportTest`)
- **Licensed test set** (`american_house.glb` CC-BY-NC-4.0 excluded!): `Car.glb`, `audi_tt_wheel.glb` (×4 mounted), `pine_tree_01.glb`, `bone_rock_collection_1.glb`, `little_shop.glb`, `road_barrier_collection.glb`, `small_rocks.glb`, `crickets.wav`, `tire_roll.mp3`, and generated `dusk_sunset.hdr`.
- **Reopen Result:** **`ok=YES`**, `objects=112`, `loadedTex=125`, `openMs=12,033.4 ms` (~12.0 s — driven by full 2K PNG/GLB re-decoding on open).

## Real Visual Verification
- [v372_hierarchy_fixed.png](assets/horizon_drive_audit/v372_hierarchy_fixed.png)
- [v372_tree_shop_fixed.png](assets/horizon_drive_audit/v372_tree_shop_fixed.png)
- [v375_combined_hdr_sky.png](assets/horizon_drive_audit/v375_combined_hdr_sky.png) — Final combined licensed scene showing matte concrete walls (fixed SpecGloss metallic bug), Car + 4 mounted wheels (`0.18×`), alpha-cutout pine tree + shadows, barriers, rocks, and real Radiance `.hdr` dusk skybox + reflections.

## Complete Documentation Deliverables
- [HORIZON_V0372_TEST_REPORT.md](HORIZON_V0372_TEST_REPORT.md)
- [HORIZON_V0373_TEST_REPORT.md](HORIZON_V0373_TEST_REPORT.md)
- [HORIZON_V0374_TEST_REPORT.md](HORIZON_V0374_TEST_REPORT.md)
- [HORIZON_V0375_FINAL_REPORT.md](HORIZON_V0375_FINAL_REPORT.md)
- [HORIZON_ASSET_PIPELINE.md](HORIZON_ASSET_PIPELINE.md)
- [HORIZON_ANIMATION_SYSTEM.md](HORIZON_ANIMATION_SYSTEM.md)
- [HORIZON_CAMERA_AND_SCRIPTING_API.md](HORIZON_CAMERA_AND_SCRIPTING_API.md)
- [HORIZON_AUDIO_ENGINE.md](HORIZON_AUDIO_ENGINE.md)
- [HORIZON_MEMORY_OPTIMISATION.md](HORIZON_MEMORY_OPTIMISATION.md)
- [HORIZON_DRIVE_READINESS_REPORT.md](HORIZON_DRIVE_READINESS_REPORT.md)
- Updated [README.md](../README.md) & [CHANGELOG.md](../CHANGELOG.md)

## Known Notes & Safety Confirmation
- `website/` and `dist/` installer files were intentionally left untouched per project safety instructions until a public release is authorized.
- No Git commit, push, tag, or GitHub release was created.
- No Horizon Drive gameplay or promotional video was created.
- Next recommended polish before large-scale showcase scenes: `GL_R8` storage for `#rough`/`#metal` splits, cached GLB scene loading to cut `openMs` & VRAM, indexed `EBO` rendering, offline `.exr → .hdr/.png` conversion for the two Poly Haven skies, and completing source license verification for `Car.glb` and audio files.
