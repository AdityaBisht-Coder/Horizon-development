# Building Horizon Engine (`v0.39.2`)

This guide documents the **actual verified Windows build configurations** defined in `CMakeLists.txt`.

## Requirements

- **OS:** Windows 10 or Windows 11 (64-bit / x64)
- **Compiler:** Visual Studio 2022 or newer (Build Tools or IDE) with **Desktop development with C++** (MSVC C++20, `/W4`)
- **Build System:** CMake **3.20+**
- **Generator:** `NMake Makefiles` (standard tested generator inside an **x64 Native Tools Command Prompt for Visual Studio**; `Ninja` or Visual Studio generators also work if configured for x64)
- **Graphics:** OpenGL 3.3 Core compatible GPU (including integrated GPUs)
- **OS Libraries (linked on Win32):** `opengl32`, `winmm` (WaveOut software mixer), `mfplat`, `mfreadwrite`, `mfuuid` (Windows Media Foundation audio decoding)
- **C# Scripting (optional for native-only builds):**
  - Runtime: **.NET 8.0+ x64 Shared Runtime** (`hostfxr.dll`, `Microsoft.NETCore.App` major ≥ 8)
  - Compiler: Roslyn `csc.exe` (included with VS Build Tools) or `.NET 8+ SDK` (`dotnet` CLI)

## CMake Options

| Option | Default | Effect |
| --- | --- | --- |
| `HORIZON_ENABLE_JOLT` | **`ON`** | Builds `HorizonJolt` using pinned **Jolt Physics `v5.7.0`** (`cf16769bb0ede9c45d57d06068ff0689e9702f5c`, MIT License). Set `OFF` to skip Jolt completely. |
| `HORIZON_ENABLE_FMOD` | **`OFF`** | Enables the optional Windows x64 **FMOD Studio** audio adapter (`FmodAudioBackend`). Requires a locally installed SDK passed via `-DHORIZON_FMOD_SDK_ROOT`. Proprietary FMOD files are **not** bundled or downloaded. |
| `HORIZON_FMOD_SDK_ROOT` | `""` | Path to a local `FMOD Studio API Windows` installation (or falls back to `$env:HORIZON_FMOD_SDK_ROOT`). |

## `FetchContent` Dependencies

CMake automatically fetches open-source dependencies at configure time (Git + network access required unless cached locally):

| Dependency | Repository / Pinned Tag | Notes |
| --- | --- | --- |
| **GLFW** | `https://github.com/glfw/glfw.git` — `3.4` | Examples/tests/docs/install disabled |
| **Dear ImGui** | `https://github.com/ocornut/imgui.git` — `v1.91.9b` | Non-docking master branch |
| **Jolt Physics** | `https://github.com/jrouwe/JoltPhysics.git` — `cf16769bb0ede9c45d57d06068ff0689e9702f5c` (`v5.7.0`) | Only when `HORIZON_ENABLE_JOLT=ON`; auto-uses `build/_deps/jolt-src` if already present locally |

Vendored headers under `external/` (`glad`, `stb_image`, `stb_image_write`, `cgltf`) require **no** network download.

## Standardized Build Directories

```text
build/
  development/      # Debug build (default options)
  release_nofmod/   # Public MIT Release build (HORIZON_ENABLE_FMOD=OFF)
  release_fmod/     # Optional local Release build with user-supplied FMOD SDK
dist/
  HorizonEngine-v0.39.2/   # Packaged distribution output
```

## Configure & Build (Public MIT Release — FMOD OFF, Jolt ON)

Open an **x64 Native Tools Command Prompt for Visual Studio** (or run `vcvars64.bat` in `cmd.exe`), then run:

```bat
cmake -S . -B build/release_nofmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF -DHORIZON_ENABLE_JOLT=ON
cmake --build build/release_nofmod
```

To build **without** Jolt Physics (minimal native build):

```bat
cmake -S . -B build/release_nojolt -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF -DHORIZON_ENABLE_JOLT=OFF
cmake --build build/release_nojolt
```

### Offline / Cached `FetchContent` Overrides

```bat
cmake -S . -B build/release_nofmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release ^
  -DFETCHCONTENT_SOURCE_DIR_GLFW=<path>/glfw-src ^
  -DFETCHCONTENT_SOURCE_DIR_IMGUI=<path>/imgui-src ^
  -DFETCHCONTENT_SOURCE_DIR_JOLTPHYSICS=<path>/jolt-src
cmake --build build/release_nofmod
```

*(If `mspdbsrv.exe` is restricted in a sandboxed environment, add `-DCMAKE_POLICY_DEFAULT_CMP0141=NEW -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded`.)*

## Configure & Build (Debug)

```bat
cmake -S . -B build/development -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Debug -DHORIZON_ENABLE_FMOD=OFF
cmake --build build/development
```

## Optional Local FMOD Studio Build (Windows x64 Only)

Requires manually installing the FMOD Studio API SDK (see [docs/audio/FMOD_LICENSING_REVIEW.md](docs/audio/FMOD_LICENSING_REVIEW.md)):

```bat
cmake -S . -B build/release_fmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release ^
  -DHORIZON_ENABLE_FMOD=ON ^
  -DHORIZON_FMOD_SDK_ROOT="C:\Program Files\FMOD SoundSystem\FMOD Studio API Windows"
cmake --build build/release_fmod
```

FMOD runtime DLLs (`fmod.dll`, `fmodstudio.dll`) are **not** copied into the repository or public installers.

## Optional .NET Configuration

When Roslyn `csc.exe` and a `.NET 8/9/10` shared runtime (`Microsoft.NETCore.App`) are detected, CMake builds `HorizonManaged` (`Horizon.Core.dll`, `Horizon.Runtime.dll`, `SkyCollectorCS.Scripts.dll`) and registers `ScriptingTest`. If absent, native targets and all native CTest suites still build and run cleanly.

## Run Automated Tests (CTest)

```bat
ctest --test-dir build/release_nofmod --output-on-failure
```

To run `Horizon.exe` with Jolt Physics enabled at runtime (Horizon AABB physics remains the runtime default):

```bat
build\release_nofmod\Horizon.exe --physics jolt
```

## Build the Public Windows Installer

With Inno Setup 6 (`ISCC.exe`) installed:

```powershell
powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1 -OverwriteExisting
```

Output: `dist/HorizonEngine-0.39.2-Setup.exe` (FMOD-free public MIT installer).
