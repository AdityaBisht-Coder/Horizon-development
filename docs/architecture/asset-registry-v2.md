# Asset Registry Format v2 (`HORIZON_ASSET_REGISTRY 2`)

[← C# Scripting & ABI v4](scripting-abi-v4.md) · [Docs Index](../index.md) · Next: [Procedural World Generation](world-generation.md)

## Overview

Defined in `include/horizon/Assets/AssetRegistry.hpp` (`kAssetRegistryFormatVersion = 2`) and `src/Assets/AssetRegistry.cpp`. Stored per project at `asset_registry.hreg` (fully backward compatible with legacy v1 registries).

## Tracked Metadata per Asset

- Stable FNV-1a **GUID** (preserved across rename/move via `AssetManager::renameOrMoveAsset()`)
- Normalized forward-slash **project-relative path** (prevents filename stem collisions such as `terrain/stone.bmp` vs `buildings/stone.tga`)
- `AssetType` classification (models, textures incl. `.hdr`, materials `.hmat`, audio incl. `.mp3/.m4a/.aac/.wma/.flac`, scenes, prefabs, scripts)
- File size, last-write timestamp, and **content hash** (`findDuplicatesByHash()`)
- Import generation counter (drives GPU texture cache re-uploads)
- Missing-asset status flag, `importSettings`, and external `dependencies` (e.g., glTF `.bin` buffers & texture URIs)

## Safety & Hardening (`v0.37.0`–`v0.37.1`)

- **Strict Validation on Load:** `AssetRegistry::load()` accepts only `HORIZON_ASSET_REGISTRY` version `1` or `2`, rejecting empty GUIDs/paths, duplicate GUIDs, and duplicate relative paths instead of silently overwriting entries.
- **Path Security (`PathResolver`):** Blocks directory traversal (`..`) and absolute paths outside the project root; migrates legacy in-project absolute paths safely to portable relative paths.
- **Atomic Persistence:** Saves write to a temporary file and replace safely without deleting the existing registry first if replacement fails.
- **Transactional Open:** `ProjectManager::openProjectTransactional()` verifies `registry.save()` and never overwrites an existing registry if startup scene loading fails.
