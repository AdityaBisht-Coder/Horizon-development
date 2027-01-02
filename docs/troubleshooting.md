# Troubleshooting Guide

Common verified issues in Horizon Engine `v0.39.2`, their actual causes, and exact fixes.

---

## Installation & Runtime Startup

| Symptom | Cause | Fix |
| --- | --- | --- |
| Installer aborts with missing `.NET` runtime | `managed/Horizon.runtimeconfig.json` requires x64 `Microsoft.NETCore.App` major version `>= 8` plus `hostfxr.dll`. | Install the **x64 .NET 8.0 Runtime** (or newer major version) from Microsoft and confirm with `dotnet --list-runtimes`. The full SDK is only needed to compile new C# scripts. |
| `Horizon.exe` fails to initialize graphics | GPU driver does not provide an **OpenGL 3.3 Core** context. | Update GPU drivers and confirm OpenGL 3.3 Core support. On integrated GPUs, use the **Low** quality preset if frame times are high. |
| `Horizon.exe MyGame.hproj` opens the default editor instead of the game | `src/main.cpp` only parses explicit `--flag value` pairs and ignores bare positional paths. | Use `Horizon.exe --game MyGame.hproj` (standalone) or `Horizon.exe --project MyGame.hproj` (Editor). See [CLI Reference](developer-guide/cli-reference.md). |
| `Unknown physics backend '...'` (exit code `1`) | `--physics` only accepts `horizon` or `jolt`. | Pass `--physics horizon` or `--physics jolt`. |
| Missing `*.hscene` or startup scene fails to open | Project open rejects failed startup scenes instead of silently loading a fallback demo. | Verify `STARTUP_SCENE` in the `.hproj` file exists relative to the project root and inspect the Console/error dialog details. |

---

## C# Scripting & Hot-Reload

| Symptom | Cause | Fix |
| --- | --- | --- |
| C# script compilation fails ("Could not locate Roslyn csc.exe compiler") | No explicit path, `HORIZON_CSC`/`CSC`, or Visual Studio Roslyn `csc.exe` was found. | Install Visual Studio Build Tools (with Roslyn `csc.exe`), or set `HORIZON_CSC` to the full path of `csc.exe`. |
| Compiler discovery finds `csc.dll` and invocation fails on Windows | Fallback step 4 in `ScriptCompiler::findCSharpCompiler()` finds `dotnet/sdk/*/Roslyn/bincore/csc.dll`, which `compileScripts()` invokes directly rather than via `dotnet`. | Set `HORIZON_CSC` to a Roslyn `csc.exe` binary, or build your script assembly externally using `dotnet build`. |
| Hot-reload leaves old script behavior active | Validate-before-unload keeps the previous collectible `AssemblyLoadContext` alive whenever the candidate DLL fails to load or validate. | Check the Console panel for compiler diagnostics or managed exceptions, fix the error, and recompile. |
| Need breakpoints inside C# scripts | Horizon Studio has no embedded breakpoint debugger. | Compile with `/debug:portable` PDBs and attach VS Code, Visual Studio, or Rider to `Horizon.exe`. |

---

## Editor, Assets & Rendering

| Symptom | Cause | Fix |
| --- | --- | --- |
| Keyboard shortcuts (`Q`/`W`/`E`/`R`/`F`/`F5`) stop firing | All shortcuts respect `ImGui::GetIO().WantCaptureKeyboard \|\| WantTextInput`. | Click outside any text input/search box or back inside the Scene Viewport. |
| Panel layout looks cramped or corrupted | `editor_layout.ini` (`HORIZON_LAYOUT 1`) may contain unwanted proportions. | Use **`View → Reset Workspace Layout`**. |
| Point light appears ignored in a scene | Point light caps are enforced (4 on **Medium**, 8 on **High**, unlit on **Low**). | Check `droppedPointLights` in the **Profiler** tab, switch to **High**, or reduce active point lights. |
| Soft Glow doesn't look like multi-pass bloom | The built-in core renderer's `Soft Glow` is a single-pass bright-threshold lift in the PBR fragment shader, not a multi-pass separable Gaussian bloom pipeline. | Treat `Soft Glow` as a lightweight highlight lift on OpenGL 3.3 Core. |
| Rotated box collider behaves as axis-aligned | The built-in `horizon` physics backend uses AABBs for `Box` colliders (no OBB). | Run with `--physics jolt` (compiled ON by default via `HORIZON_ENABLE_JOLT=ON`). |
| Moving an asset in File Explorer breaks references | Renaming outside the Editor bypasses GUID migration. | Rename or move assets inside the Editor **Asset Browser** so `AssetManager::renameOrMoveAsset()` preserves FNV-1a GUIDs in `asset_registry.hreg`. |

---

## Audio

| Symptom | Cause | Fix |
| --- | --- | --- |
| `.ogg` audio file fails to load | Built-in `AudioEngine` decodes `.wav` natively and `.mp3`, `.m4a`, `.aac`, `.wma`, `.flac` via Win32 Media Foundation — `.ogg` is not supported. | Convert `.ogg` files to `.wav`, `.flac`, or `.m4a`. |
| Non-WAV compressed audio fails outside Windows | Compressed decoding uses Win32 Media Foundation (`mfplat.lib`, `mfreadwrite.lib`, `mfuuid.lib`). | Use `.wav` for portable audio across non-Windows environments. |
| FMOD option missing in build | `HORIZON_ENABLE_FMOD` defaults to **`OFF`**. | Public releases use the built-in 32-voice WaveOut mixer; enabling FMOD requires a local FMOD Studio SDK and `-DHORIZON_ENABLE_FMOD=ON -DHORIZON_FMOD_SDK_ROOT=<path>`. |

---

## Build, CTest & Packaging

| Symptom | Cause | Fix |
| --- | --- | --- |
| `ctest` reports 37/39 tests as `Not Run` | The build directory only compiled `--target Horizon` (common with `build/release_nofmod`). | Build all targets (`cmake --build build/release --config Release`) before running `ctest --test-dir build/release --output-on-failure`. |
| Export reports missing `SCRIPT_ASSEMBLY` error | Strict validation in `BuildPipeline` fails exports when a configured script assembly or `managed/` runtime file is missing. | Recompile the project's script `.dll` and confirm `build/<profile>/managed/` is present before exporting. |
| `tools/build_installer.ps1` reports missing `THIRD_PARTY_NOTICES.md` or `ATTRIBUTIONS.md` | `scripts/package_game.ps1` still uses an older copy list (`v0.34.2` default) and does not copy notice files or subdirectories under `docs/`. | Copy `THIRD_PARTY_NOTICES.md` and `ATTRIBUTIONS.md` into `dist/HorizonEngine-v0.39.2/` before running `build_installer.ps1`. See [Release & Packaging](developer-guide/release-and-packaging.md). |
| Installer logs needed for debugging setup failures | Inno Setup logs automatically (`SetupLogging=yes`). | Inspect the latest `Setup Log *.txt` file in `%TEMP%`. |

---

## Related Guides

- [Documentation Index](index.md)
- [Installation Guide](getting-started/installation.md)
- [Building from Source](getting-started/building-from-source.md)
- [Testing & CTest](developer-guide/testing-and-ctest.md)
