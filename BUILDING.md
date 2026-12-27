# Building Horizon Engine v0.32.0

## Requirements

- **OS:** Windows 10/11 (x64)
- **Compiler:** Visual Studio 2022/2026 Build Tools with MSVC (C++20)
- **Build System:** CMake 3.20+
- **Graphics:** OpenGL 3.3 Core capable GPU (including integrated GPUs)
- **C# Runtime (optional for native-only builds):** .NET 8+ Runtime (`hostfxr.dll`)
- **C# Compiler (optional for native-only builds):** Roslyn `csc.exe` (included with Visual Studio Build Tools) or .NET 8+ SDK
- **Dependencies:** GLFW 3.4 & Dear ImGui 1.91.9b (fetched via CMake `FetchContent` or cached locally)

## Standardized Build Directories

```
build/
  development/   # Debug/development build output
  release/       # Optimized release build output
dist/
  HorizonEngine-v0.32.0/   # Packaged distribution ready to run
```

## Configure & Build (Release)

Open an **x64 Native Tools Command Prompt for Visual Studio**:

```bat
cmake -S . -B build/release -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
```

To build using locally cached dependencies (offline):

```bat
cmake -S . -B build/release -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release ^
  -DFETCHCONTENT_SOURCE_DIR_GLFW=<path>/glfw-src ^
  -DFETCHCONTENT_SOURCE_DIR_IMGUI=<path>/imgui-src
cmake --build build/release
```

If using MSVC in a sandboxed environment where `mspdbsrv.exe` is restricted, add:

```bat
-DCMAKE_POLICY_DEFAULT_CMP0141=NEW -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded
```

## Configure & Build (Development)

```bat
cmake -S . -B build/development -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/development
```

## Optional .NET Configuration

When Roslyn `csc.exe` and a `.NET 8/9/10` shared runtime (`Microsoft.NETCore.App`) are detected, CMake builds `HorizonManaged` (`Horizon.Core.dll`, `Horizon.Runtime.dll`, `SkyCollectorCS.Scripts.dll`) and registers `ScriptingTest`.

If either prerequisite is absent:
- The native engine and all 12 native CTest suites still build and run normally.
- CMake prints `ScriptingTest skipped: Roslyn csc or .NET 8+ shared runtime not found.` and omits `ScriptingTest` instead of misreporting it as passed.

## Run Automated Tests

```bat
ctest --test-dir build/release --output-on-failure
```

## Package Release Distribution

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package_game.ps1 -BuildDir build/release -OutputDir dist/HorizonEngine-v0.32.0
```
