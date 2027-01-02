# Your First Project

[← Building from Source](building-from-source.md) · [Docs Index](../index.md) · Next: [Editor Layout](../manual/editor-layout.md)

## 1. Launch Horizon Studio

From an installed copy (Start Menu) or from a source build:

```powershell
.\build\release_nofmod\Horizon.exe
```

On launch, the **Horizon Studio Welcome Screen** appears (`HORIZON_VERSION 0.39.2`) with recent projects, quick documentation links, and project creation controls.

## 2. Create a New Project

1. Click **Create New Project**.
2. Pick an empty directory (recommended: under `Documents\Horizon Projects\MyFirstGame` — never inside `C:\Program Files\Horizon Engine`).
3. Enter a valid project name (avoid Windows reserved characters `/\:*?"<>|`, trailing dots/spaces, or overwriting an existing `.hproj`).
4. Choose a starter template (`Empty 3D (PBR)` or `Sky Collector (C#)`).
5. Click **Create**. Horizon initializes `.hproj` (`HORIZON_PROJECT 1`), startup scene (`HORIZON_SCENE 2`), and folders for `assets/`, `scenes/`, `scripts/`, and `prefabs/`.

## 3. Run the Included C# Example (`SkyCollectorCS`)

Try the open-source C# reference project immediately in standalone game mode or in the Editor:

```powershell
# Standalone game mode (no editor chrome)
.\build\release_nofmod\Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj

# Open inside Horizon Studio Editor
.\build\release_nofmod\Horizon.exe --project examples\SkyCollectorCS\SkyCollectorCS.hproj
```

Press **`F5`** in the Editor to enter Play Mode, and **`F5`** / **`Esc`** to stop and restore the pre-Play scene.

## 4. Build & Export a Standalone Copy

1. Open the **Build & Export** tab in the bottom drawer.
2. Select profile (**Release** or **Development**) and an output directory.
3. Click **Export Standalone Game**. Horizon runs strict pre-export validation, stages files into `<output>.staging-*`, writes `export_manifest.txt` and `RunGame.bat`, and promotes the directory atomically on success.

Next steps:
- Learn the workspace: [Editor Layout & Panels](../manual/editor-layout.md)
- Build a game step-by-step: [Tutorial 1 — C# Collectible Game](../tutorials/01-collectible-game-cs.md)
