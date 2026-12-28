# Projects, Asset Registry, Runtime & Export (v0.34.0)

## `.hproj` Project Format

Projects are managed by `ProjectManager` (`include/horizon/Project/Project.hpp`) with folders for `assets/`, `scenes/`, `scripts/`, and `prefabs/`.

```
HORIZON_PROJECT 1
NAME "SkyCollectorCS"
VERSION "0.31.0"
ENGINE_VERSION "0.31.0"
ASSET_REGISTRY "asset_registry.hreg"
STARTUP_SCENE "sky_collector_cs.hscene"
ASSETS_DIR "assets"
SCENES_DIR "."
SCRIPTS_DIR "."
SCRIPT_ASSEMBLY "scripts/SkyCollectorCS.Scripts.dll"
WINDOW 1280 720
QUALITY medium
END_PROJECT
```

Create a project from **File → New Project...** using either `Empty 3D (PBR)` or `Sky Collector (C#)`.

## Asset Registry v2 & Project-Relative Paths (`v0.31.0` – `v0.34.0`)

- **`asset_registry.hreg` (`HORIZON_ASSET_REGISTRY 2`, v1 compatible):** Automatically generated/scanned when creating or opening a project. Tracks each asset's stable FNV-1a **GUID**, normalized forward-slash **relative path**, asset type, file size, last-write ticks, content hash, import generation, missing status, `importSettings`, and external `dependencies` (such as glTF `.bin` buffers and texture URIs).
- **Stable GUIDs Across Rename/Move (`v0.34.0`):** `AssetManager::renameOrMoveAsset()` renames or relocates files inside the project while preserving the exact GUID and migrating in-memory mesh/texture caches.
- **Duplicate Content Detection (`v0.34.0`):** `AssetRegistry::findDuplicatesByHash()` flags identical files across folders inside the Asset Browser.
- **No Filename Stem Collisions:** `assets/terrain/stone.bmp` and `assets/buildings/stone.tga` receive distinct GUIDs and cache keys.
- **Path Security (`PathResolver`):** Rejects directory traversal (`..`) and absolute paths outside the project root while safely migrating legacy absolute paths located inside the project to portable relative paths.
- **Reimport & Missing Diagnostics:** Use **Assets → Reimport Changed** in the Editor (or `AssetManager::reimportAsset(guidOrPath)`) to update modified assets and bump GPU texture generations. Missing assets and missing glTF `.bin` dependencies never crash or silently substitute unrelated files.
- **Supported Formats:** `.obj`, `.gltf`, `.glb`, `.bmp`, `.tga`, `.ppm`, `.png`, `.jpg`/`.jpeg`, `.wav`.

## Migrating from v0.30 Projects

v0.30 `.hproj` and `HORIZON_SCENE 1`/`2` files remain fully compatible:
1. Open the project in Horizon v0.31.
2. `AssetManager` scans `assets/` automatically and creates `asset_registry.hreg`.
3. Legacy absolute OBJ/asset paths located inside the project root are safely migrated to relative paths on load and written portably on next save.
4. Add `ASSET_REGISTRY "asset_registry.hreg"` to `.hproj` only if using a custom registry filename (otherwise `asset_registry.hreg` is used by default).

## Standalone Runtime CLI

```bat
Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
Horizon.exe --scene examples\FirstPlayable\sky_collector.hscene
Horizon.exe --version
```

- `--game` launches directly into playable mode without editor chrome.
- Failed loads report explicit errors and never silently fall back to the demo scene.

## Hardened Export Pipeline (`BuildPipeline`)

From the **Build & Export** tab (or `BuildPipeline::exportStandaloneGame`):
1. **Profile-Aware Binary Selection:** `Development` selects `build/development/Horizon.exe`; `Release` selects `build/release/Horizon.exe` (via `BuildPipeline::resolveBinaryDirForProfile`).
2. **Strict Validation:**
   - Missing engine executable or startup scene → **Error**.
   - Configured `SCRIPT_ASSEMBLY` missing → **Error** (no longer silently exported without scripts).
   - Required managed runtime files missing when scripts are configured → **Error**.
   - Missing registered assets or `.NET 8+` hostfxr on build machine → **Warning**.
3. **Atomic Staged Export:** Copies executable, `managed/`, `.hproj`, `asset_registry.hreg` (if present), startup scene, script assembly, and nested `assets/` recursively into a temporary `<output>.staging-*` directory, verifies copied files, writes `export_manifest.txt` and quoted `RunGame.bat` (safe for paths with spaces), and promotes to the final output directory only if zero errors occurred. On failure, staging is cleaned up cleanly.
4. **Rich `export_manifest.txt`:** Records `Game`, `ProjectVersion`, `Engine`, `EngineVersion` (`0.31.0`), `Profile`, `SourceExecutable`, `BuildTimestamp` (UTC), `StartupScene`, `ScriptAssembly`, `AssetRegistry`, `RuntimeRequirements`, `IncludedAssetCount`, `Files`, and `Status: SUCCESS`.
