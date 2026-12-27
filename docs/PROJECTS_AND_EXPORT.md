# Projects, Standalone Runtime & Export (v0.30.0)

## `.hproj` Project Format

Projects are managed by `ProjectManager` (`include/horizon/Project/Project.hpp`) with folders for `assets/`, `scenes/`, `scripts/`, and `prefabs/`.

```
HORIZON_PROJECT 1
NAME "SkyCollectorCS"
VERSION "0.30.0"
ENGINE_VERSION "0.30.0"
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

## Standalone Runtime CLI

```bat
Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
Horizon.exe --scene examples\FirstPlayable\sky_collector.hscene
Horizon.exe --version
```

`--game` launches directly into playable mode without editor chrome.

## Export Pipeline

From the **Build & Export** tab (or `BuildPipeline::exportStandaloneGame`):
1. Validates engine binary, managed assemblies, `.NET 8+` runtime (`hostfxr`), startup scene, and optional script DLL.
2. Copies the renamed game executable, `managed/`, `.hproj`, startup scene, script assembly, and `assets/`.
3. Generates `RunGame.bat` and `export_manifest.txt`.
