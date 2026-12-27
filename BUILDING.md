# Building Horizon Engine v0.30.0

## Requirements

- **OS:** Windows 10/11 (x64)
- **Compiler:** Visual Studio 2022/2026 Build Tools with MSVC (C++20)
- **Build System:** CMake 3.20+
- **Graphics:** OpenGL 3.3 Core capable GPU (including integrated GPUs)
- **C# Runtime:** .NET 8+ Runtime (`hostfxr.dll`)
- **C# Compiler:** Roslyn `csc.exe` (included with Visual Studio Build Tools) or .NET 8+ SDK
- **Dependencies:** GLFW 3.4 & Dear ImGui 1.91.9b (fetched via CMake `FetchContent` or cached locally)

## Standardized Build Directories

```
build/
  development/   # Debug/development build output
  release/       # Optimized release build output
dist/
  HorizonEngine-v0.30.0/   # Packaged distribution ready to run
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

## Configure & Build (Development)

```bat
cmake -S . -B build/development -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/development
```

## Run Automated Tests

```bat
ctest --test-dir build/release --output-on-failure
```

## Package Release Distribution

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package_game.ps1 -BuildDir build/release -OutputDir dist/HorizonEngine-v0.30.0
```
