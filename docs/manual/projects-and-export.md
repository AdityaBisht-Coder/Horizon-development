# Projects, Runtime & Export

[← Assets & Materials](assets-and-materials.md) · [Docs Index](../index.md) · Next: [Profiling & Benchmarking](profiling-and-benchmarks.md)

## `.hproj` Project Format (`HORIZON_PROJECT 1`)

Managed by `ProjectManager` (`include/horizon/Project/Project.hpp`). Example from `examples/SkyCollectorCS/SkyCollectorCS.hproj`:

```text
HORIZON_PROJECT 1
NAME "SkyCollectorCS"
VERSION "0.32.0"
ENGINE_VERSION "0.32.0"
STARTUP_SCENE "sky_collector_cs.hscene"
ASSETS_DIR "assets"
SCENES_DIR "."
SCRIPTS_DIR "."
SCRIPT_ASSEMBLY "scripts/SkyCollectorCS.Scripts.dll"
WINDOW 1280 720
QUALITY medium
END_PROJECT
```

- Writes use atomic `.tmp` + flush + `MoveFileExW` / `std::rename` so crashes never corrupt existing `.hproj` files.
- `ProjectManager::load()` validates tokens, requires `END_PROJECT`, rejects path-escaping `STARTUP_SCENE`/`SCRIPT_ASSEMBLY` paths, and clamps `WINDOW` dimensions (`320–7680 × 240–4320`).
- `ProjectManager::openProjectTransactional()` stages config, assets, and startup scene into isolated instances before swapping state — on failure, the previous project remains intact and `AssetRegistry` is not overwritten.
- `asset_registry.hreg` uses **`HORIZON_ASSET_REGISTRY 2`** (v1 backward compatible); see [Asset Registry Format v2](../architecture/asset-registry-v2.md).

## Standalone Runtime CLI

```powershell
Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj --physics jolt
Horizon.exe --scene examples\FirstPlayable\sky_collector.hscene
Horizon.exe --version
```

See [CLI Reference](../developer-guide/cli-reference.md) for all 6 flags verified in `src/main.cpp`.

## Hardened Export Pipeline (`BuildPipeline`)

Available in the **Build & Export** tab (or `BuildPipeline::exportStandaloneGame`):
1. **Profile-Aware Binary Selection:** `Development` picks `build/development/Horizon.exe`; `Release` picks `build/release/Horizon.exe` (via `resolveBinaryDirForProfile`).
2. **Strict Pre-Export Validation:**
   - Missing engine executable or startup scene → **Error**.
   - Configured `SCRIPT_ASSEMBLY` missing → **Error**.
   - Required managed runtime files missing when scripts are configured → **Error**.
   - Missing registered assets or `.NET 8+` `hostfxr` → **Warning**.
3. **Atomic Staged Export:** Copies executable, `managed/`, `.hproj`, `asset_registry.hreg` (if present), startup scene, script assembly, and nested `assets/` into `<output>.staging-*`, writes `export_manifest.txt` and quoted `RunGame.bat`, verifies copied files, and promotes only if zero errors occurred (cleaning up staging on failure).
4. **Manifest (`export_manifest.txt`):** Records `Game`, `ProjectVersion`, `Engine`, `EngineVersion`, `Profile`, `SourceExecutable`, `BuildTimestamp` (UTC), `StartupScene`, `ScriptAssembly`, `AssetRegistry`, `RuntimeRequirements`, `IncludedAssetCount`, `Files`, and `Status`.
