# System Requirements

[← Docs Index](../index.md) · Next: [Installation](installation.md)

## Running Horizon Studio & Exported Games

| Requirement | Minimum | Recommended |
| --- | --- | --- |
| **OS** | Windows 10 (64-bit / x64) | Windows 11 (64-bit / x64) |
| **CPU** | Dual-core x64 processor | Quad-core x64 processor |
| **RAM** | 4 GB | 8–16 GB |
| **GPU** | OpenGL 3.3 Core compatible (integrated GPUs supported) | Intel Arc / modern integrated or discrete GPU |
| **Disk Space** | ~150 MB free | 1 GB+ for projects & builds |
| **Audio (Win32)** | Windows `winmm` + Media Foundation *(OS components)* | Standard stereo output device |
| **.NET Runtime** | **.NET 8.0+ x64 Shared Runtime** (`hostfxr.dll`, `Microsoft.NETCore.App` ≥ 8) *(required for C# scripting)* | .NET 8 / 9 / 10 x64 |

> **Runtime vs. SDK:** `managed/Horizon.runtimeconfig.json` targets `net8.0` with `rollForward: LatestMajor`. Playing games or running Horizon Studio does **not** require the `.NET SDK` or Visual Studio — only the `.NET 8+` runtime.

Verify installed runtimes in PowerShell:

```powershell
dotnet --list-runtimes
# Expect: Microsoft.NETCore.App 8.x.x (or 9.x.x / 10.x.x)
```

## Building from Source or Compiling C# Scripts

| Tool | Purpose | Required For |
| --- | --- | --- |
| Visual Studio 2022+ (or Build Tools) with **Desktop development with C++** | MSVC C++20 compiler (`cl.exe` x64) & `nmake` | Building engine from source; Roslyn `csc.exe` for compiling C# |
| **CMake 3.20+** | Project configuration & CTest | Building engine from source |
| **Git** | Cloning repo & `FetchContent` dependencies | Building engine from source (unless cached offline) |
| **.NET 8+ SDK** *(optional if VS Roslyn `csc.exe` exists)* | `dotnet` CLI / script compilation | Compiling custom C# scripts |
| **Inno Setup 6** *(optional)* | `ISCC.exe` installer compiler | Building Windows Setup executable |
| **Python 3 + `reportlab`, `pymupdf`, `pillow`** *(optional)* | `documentation/build_handbook.py` | Regenerating Official PDF Handbook |
| **FMOD Studio API Windows** *(optional, proprietary)* | Local `HORIZON_ENABLE_FMOD=ON` builds only | Custom FMOD builds; **never** required for public builds |

See [Building from Source](building-from-source.md) for exact commands.
