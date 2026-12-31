# Horizon Engine v0.38.0 — Rendering & Environment Foundations Report

**Version:** `0.38.0` (upgraded from `0.37.5`)  
**Branch:** `media/horizon-official-trailer`  
**Compatibility:** `kScriptingAbiVersion = 3` · `kSceneFormatVersion = 2` (100% preserved)  
**Hardware Tested:** Intel® Arc™ 130T GPU (8 GB), OpenGL 3.3 Core (`GL_TIME_ELAPSED` hardware timers)

---

## 1. Architecture Summary

All new rendering foundations live cleanly inside existing C++20 / OpenGL 3.3 Core modules with zero new third-party dependencies:

| Module | File(s) | Purpose |
|---|---|---|
| **Environment Systems** | `include/horizon/Renderer/EnvironmentSystems.hpp`, `src/Renderer/EnvironmentSystems.cpp` | `Plane`, `Frustum` (Gribb–Hartmann 6-plane extraction, Arvo conservative `transformAABB`, sphere/AABB intersection), `FogMode` / `FogSettings` (`None`/`Linear`/`Exp`/`Exp2`, height falloff, `skyHorizonBlend`, `sanitize`, `evaluateFactor`), `LODLevel` (optional `hasMaterialOverride` + `Material`), `LODGroup` (hysteresis anti-flicker, bias), `InstanceData` / `InstanceGpuPacket` / `InstancedGroup`, and `EnvironmentMeshes` (`createGrassTuft`, `createSimplifiedPineLOD`, `createCrossBillboardLOD`). |
| **Math** | `include/horizon/Core/Math.hpp` | Added `AABB::isValid()` and `AABB::expand(const Vec3&)`. |
| **Profiler Stats** | `include/horizon/Core/Profiler.hpp` | Added `RenderStats` fields: `culledObjects`, `totalInstances`, `visibleInstances`, `culledInstances`, `instancedDrawCalls`, `lodCounts[4]`, `cpuSubmitMs`. |
| **Graphics Settings** | `include/horizon/Renderer/GraphicsSettings.hpp` | Added `enableFrustumCulling`, `enableInstancing`, `enableLOD`, `lodBias`, `lodHysteresis`, `vegetationDensity`, `vegetationRenderDistance`, `shadowDistance`, `shadowBiasScale`, `shadowNormalBias`, `fog`, `enableAtmosphericBlend`, `horizonHazeHeight`, `enableSunDisc`, plus per-preset defaults. |
| **World** | `include/horizon/Scene/World.hpp`, `src/Scene/World.cpp` | Added `instancedGroups` (`createInstancedGroup`, `removeInstancedGroup`, `findInstancedGroupByName`, `getInstancedGroups`, `getInstancedGroupCount`), cleared/swapped on `clear()` / `swap()`. |
| **Renderer** | `include/horizon/Renderer.hpp`, `src/Renderer/Renderer.cpp` | Added `pbrInstancedShader` (`locations 3..6` `mat4` model + `location 7` `vec3` tint, divisor `1`, sharing `pbrFrag`) and `shadowInstancedShader` (supporting `alphaMode: MASK` cutout shadows); per-LOD optional material binding in both passes; cached `lastLightSpaceMatrix`; hoisted `LODGroup tuned` out of the per-instance loop; atmospheric fog & sky horizon blending in `pbrFrag` and `skyFrag`; `cpuSubmitMs` timing; `destroyInstanceBuffers()` cleanup. |
| **Editor** | `src/Editor/Editor.cpp` | Added collapsible `Culling, Instancing & LOD (v0.38)`, `Atmospheric Fog & Sky`, and `Shadows (Single-Map PCF)` sections inside the `Graphics` tab with live `RenderStats` readouts. |
| **Tests** | `tests/RenderingV380Test.cpp`, `tests/EnvV375Test.cpp` | Added 24th CTest suite (`RenderingV380Test`); updated `EnvV375Test` to assert `>= 0.37.5` instead of hardcoding `"0.37.5"`. |

---

## 2. Key Visual Fixes Found via Screenshot Inspection

Initial visual inspection of the 4 Intel Arc 130T `1920×1080` renders immediately revealed three real defects that were fixed before finalizing `v0.38.0`:

1. **LOD1 / LOD2 Bark-Atlas Mismatch:** Reusing `pine_tree_01.glb`'s alpha-cutout branch/bark texture across simplified cone (`LOD1`) and billboard (`LOD2`) geometry produced hollow striped cones and vertical wooden cards in the valley overview. **Fix:** Added optional `LODLevel::hasMaterialOverride` + `Material` in `EnvironmentSystems.hpp` and `Renderer.cpp` (both main and shadow instanced passes) and replaced flat vertical rectangles in `createCrossBillboardLOD()` with crossed 3-tier tapered conifer silhouettes.
2. **Boxy Grass Tufts:** `createGrassTuft()` originally emitted flat trapezoids. **Fix:** Upgraded to curved, pointed multi-blade tufts (`3` tris per blade, `9` tris for a 3-blade tuft).
3. **Per-Instance Heap Copy:** `LODGroup tuned = lods;` previously copied a `std::vector<LODLevel>` inside the per-instance loop. **Fix:** Hoisted out of the loop, reducing `1,200`-pine `cpuSubmitMs` from `1.65 ms` → `1.40 ms` and `2,500`-pine `cpuSubmitMs` from `1.78 ms` → `1.40 ms`.

---

## 3. Real Intel Arc 130T Benchmarks (`1920×1080`, Release)

Measured via `video/HorizonDriveShowcase60/tools/horizon_v380_validator.cpp` against the real `HorizonDriveShowcase_Project` scene (in-memory only; original `v0.37.5` showcase project and `HorizonDriveController.cs` were **not** modified). Every benchmark includes **`2,400` instanced grass tufts + `220` instanced rocks + `little_shop.glb` (`CC-BY-4.0`, Shedmon)** + `Exp2` atmospheric fog + `2048×2048` texel-snapped PCF shadows + `himalayan_dusk.hdr` equirectangular sky.

**Geometry per pine LOD:** `LOD0 = 8,724 tris` (`pine_tree_01.glb`) · `LOD1 = 26 tris` (3-tier conifer) · `LOD2 = 6 tris` (crossed 3-tier conifer silhouette).

### Final Run (Post-Fix: Material Overrides + Tapered Blades + Hoisted `LODGroup`)

| Configuration | Avg Wall Time | Avg FPS | CPU Submit | GPU Time | Draws (Inst) | Visible / Total Inst (Culled) | LOD `[0, 1, 2]` | Triangles | Working Set |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Instanced+Cull+LOD (**100** pines) | `10.94 ms`* | `91.4 FPS`* | `2.02 ms` | `6.51 ms` | `55` (`5`) | `754 / 2,720` (`1,966`) | `[713, 12, 29]` | `183,103` | `1,856 MB` |
| Instanced+Cull+LOD (**500** pines) | `7.03 ms` | **142.2 FPS** | `1.51 ms` | `3.97 ms` | `55` (`5`) | `929 / 3,120` (`2,191`) | `[722, 67, 140]` | `263,715` | `1,856 MB` |
| Instanced+Cull+LOD (**1,200** pines) | `7.52 ms` | **133.0 FPS** | `1.40 ms` | `4.86 ms` | `55` (`5`) | `1,264 / 3,820` (`2,556`) | `[740, 187, 337]` | `425,049` | `1,856 MB` |
| Instanced+Cull+LOD (**2,500** pines) | `10.99 ms` | **91.0 FPS** | `1.40 ms` | `8.26 ms` | `55` (`5`) | `1,845 / 5,120` (`3,275`) | `[765, 384, 696]` | `650,425` | `1,856 MB` |
| **Instanced NO Cull/LOD (1,200 pines)** | `21.23 ms` | **47.1 FPS** | `1.36 ms` | `18.60 ms` | `74` (`3`) | `3,820 / 3,820` (`0`) | `[3,820, 0, 0]` | **`10,717,830`** | `1,857 MB` |

*\*First measurement row reflected transient cold integrated-GPU clock ramp-up during startup; subsequent rows reflect steady-state Intel Arc 130T clocks.*

**Measured improvement at `1,200` pines (`3,820` total instances):**
- **Wall frame time:** `21.23 ms` → **`7.52 ms`** (**2.82× faster**)
- **GPU render time:** `18.60 ms` → **`4.86 ms`** (**3.83× faster**)
- **Submitted triangles:** `10,717,830` → **`425,049`** (**96.0% reduction**)
- **Instanced draw calls:** Only **5** instanced calls even at **5,120** total instances (`2,500` pines + `2,400` grass + `220` rocks).

---

## 4. Validation Screenshots (Real OpenGL 3.3 Core Renders)

- [v380_01_dense_chase.png](assets/v0380_validation/v380_01_dense_chase.png) — Chase camera showing `LOD0` pines, midground conifer `LOD1` silhouettes, matte `little_shop.glb`, shadows, and `Exp2` dusk fog (`draws=55`, `inst=5`, `visInst=1363/4020`).
- [v380_02_valley_overview.png](assets/v0380_validation/v380_02_valley_overview.png) — Elevated overview showing 1,400 instanced pines across the valley fading cleanly into horizon fog (`draws=66`, `inst=5`, `visInst=1527/4020`).
- [v380_03_roadside_shop.png](assets/v0380_validation/v380_03_roadside_shop.png) — `little_shop.glb` (`CC-BY-4.0`, Shedmon) with tuned dielectric roughness (`>= 0.84`) eliminating SpecGloss dusk sheen (`draws=50`, `inst=5`, `visInst=1325/4020`).
- [v380_04_fog_peaks.png](assets/v0380_validation/v380_04_fog_peaks.png) — Pointed curved grass tufts, backlit `LOD0` conifer shadows on asphalt, sun disc, and atmospheric `Exp2` peak haze (`draws=17`, `inst=5`, `visInst=806/4020`).

---

## 5. Build & Automated Test Verification

| Configuration | Compiler Warnings (`/W4`) | CTest Result |
|---|---|---|
| Release (`build/release`) | **0 warnings, 0 errors** | **24 / 24 passed (`100%`, `19.45 s`)** |
| Debug (`build/development`) | **0 warnings, 0 errors** | **24 / 24 passed (`100%`, `50.07 s`)** |

---

## 6. Honest Limitations & Known Issues

- **Single Shadow Map (No CSM):** Shadow rendering uses a single texel-snapped PCF directional shadow map (`0/512/1024/2048/4096`) with configurable `shadowDistance`, `shadowBiasScale`, and `shadowNormalBias`. Cascaded Shadow Maps are **not** implemented yet.
- **Instancing Serialization:** `InstancedGroup` is currently a C++ runtime API; `.hscene` v2 text serialization was intentionally left unchanged to preserve 100% backward compatibility.
- **No Indexed EBO Rendering:** Meshes continue to draw with non-indexed vertex arrays (`glDrawArrays` / `glDrawArraysInstanced`).
- **LOD Transition Contrast:** The validator's `LOD1`/`LOD2` simplified conifer geometry uses a flat dark-green material override rather than a baked foliage impostor atlas, creating a visible silhouette/lighting contrast step against `LOD0`'s backlit needle alpha mesh. Production scenes should supply artist-authored decimated LOD meshes or baked impostor textures.
- **Validator Scene Placement:** In the in-memory validator harness only, `little_shop.glb`'s corner touches the road shoulder edge (no flattened pullout pad in the terrain mesh), and a few steep-slope pines hover slightly because `approxTerrainY()` estimates road-relative elevation rather than raycasting exact terrain triangles. `little_shop.glb` retains its original Cyrillic signage (`ПРОДУКТЫ`).
- **Deferred to Future Milestones:**
  - `AnimationSystem.cpp` remains unwired in `Engine`/`Renderer`/`Editor`.
  - `PhysicsWorld` remains linear-only AABB/Sphere/Capsule. Realistic vehicle dynamics (suspension raycasts, tire slip forces, weight transfer, and `HorizonDriveController.cs` refactor) belong to **`v0.39.0`**.
  - Full `HorizonTools` Blender add-on and exact terrain pullout/wheel-rig integration remain planned future work.
