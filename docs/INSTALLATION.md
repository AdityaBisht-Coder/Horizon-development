# Horizon Engine v0.32.0 — Windows Installation Guide

## System Requirements

- **Operating System:** Windows 10 or Windows 11 (64-bit / x64)
- **Graphics:** OpenGL 3.3 Core compatible GPU (supports integrated GPUs including Intel UHD/HD Graphics)
- **Required Runtime Dependency:** **.NET 8.0 (x64) Runtime** or newer major version (`.NET 9` / `.NET 10`) with `hostfxr.dll`
  - `managed/Horizon.runtimeconfig.json` targets `net8.0` with `rollForward: LatestMajor`.
  - **The full .NET SDK is NOT required** to run Horizon Studio or play exported games.
- **Optional Developer Tooling (for compiling new C# scripts):**
  - Roslyn `csc.exe` (included with Visual Studio Build Tools), **or**
  - The .NET 8+ SDK (`dotnet` CLI)

## Installing Horizon Engine

1. Run `HorizonEngine-0.32.0-Setup.exe`.
2. Review the Welcome page and accept the **MIT License** (`LICENSE`).
3. Choose an installation directory (default: `C:\Program Files\Horizon Engine`).
   - Paths containing spaces are supported.
   - To protect existing files, Setup blocks installation into an unrelated non-empty directory that does not contain an existing Horizon Engine installation.
4. Select installation components (see below).
5. Configure the Start Menu folder (default: `Horizon Engine`) and optional tasks:
   - **Create a desktop shortcut for Horizon Studio** (unchecked by default).
   - **Associate `.hproj` files with Horizon Engine** (unchecked by default; launches standalone **Play Game** mode via `Horizon.exe --game "%1"`).
6. Wait for installation to finish.
7. Optionally keep **Launch Horizon Studio** checked and click **Finish**.

## Installation Components

| Component | Type | Included Contents |
| --- | --- | --- |
| **Horizon Studio Editor & Core Runtime** | Required | `Horizon.exe`, `RunEditor.bat`, `LICENSE`, `managed/Horizon.Core.dll`, `managed/Horizon.Runtime.dll`, `managed/Horizon.runtimeconfig.json` |
| **Example Projects** | Optional | `examples/SkyCollectorCS/` (C# reference game & source scripts), `scripts/SkyCollectorCS.Scripts.dll`, `RunSkyCollectorCS.bat` |
| **Documentation** | Optional | `README.md`, `CHANGELOG.md`, `BUILDING.md`, and `docs/*.md` |

> **Note on C# Scripting:** Core managed hosting (`.NET` CoreCLR interop) is always included in the required Core component. Compiling *new* custom C# scripts inside your own projects uses external Roslyn `csc.exe` or `.NET SDK` tooling rather than bundling a compiler inside the installer.

## Runtime Dependency Detection

During startup, Setup checks for a compatible x64 `.NET Runtime` (`Microsoft.NETCore.App` major version `>= 8` plus `hostfxr.dll`) across:
1. `HKLM\SOFTWARE\dotnet\Setup\InstalledVersions\x64\sharedhost` (`Path`)
2. `%DOTNET_ROOT%`
3. `%ProgramFiles%\dotnet`

If no compatible runtime is found:
- Setup clearly explains the difference between the **.NET Runtime** (required) and the **.NET SDK** (optional, for script compilation).
- Setup offers to open the official Microsoft download page (`https://dotnet.microsoft.com/en-us/download/dotnet/8.0`).
- Setup exits cleanly without modifying your system or downloading/executing unverified files.

*(For automated packaging tests only, silent mode accepts `/ALLOWMISSINGDOTNET`; normal silent installs abort if the runtime is missing.)*

## Installed Directory Layout

```text
Horizon Engine\
├── Horizon.exe
├── RunEditor.bat
├── RunSkyCollectorCS.bat       (if Example Projects selected)
├── LICENSE
├── README.md                   (if Documentation selected)
├── CHANGELOG.md                (if Documentation selected)
├── BUILDING.md                 (if Documentation selected)
├── managed\
│   ├── Horizon.Core.dll
│   ├── Horizon.Runtime.dll
│   └── Horizon.runtimeconfig.json
├── scripts\
│   └── SkyCollectorCS.Scripts.dll  (if Example Projects selected)
├── examples\
│   └── SkyCollectorCS\             (if Example Projects selected)
└── docs\                           (if Documentation selected)
```

Developer build artifacts (`.obj`, CMake caches, test executables, and `editor_layout.ini`) are **never** included.

## Updating & Repairing

- Running the installer when an earlier Horizon Engine installation is detected prompts to **upgrade** while preserving user projects.
- Running the same version (`0.32.0`) prompts to **repair / reinstall**.
- Running an older installer over a newer version asks for explicit downgrade confirmation.
- Running instances of `Horizon.exe` are detected via Inno Setup's `CloseApplications` mechanism.
- Full transactional rollback is not guaranteed if the process is forcefully killed mid-copy; Inno Setup logs install steps automatically (`SetupLogging=yes`) in `%TEMP%`.

## Uninstalling

Uninstall Horizon Engine from **Settings → Apps → Installed apps**, **Control Panel → Programs and Features**, or the Start Menu **Uninstall Horizon Engine** shortcut.

- Removes installed engine binaries, managed assemblies, shortcuts, installer registry keys, and optional `.hproj` file associations created by Setup.
- **Never** deletes user-created projects or `Documents\Horizon Projects`.
- If `editor_layout.ini` exists in the install directory during interactive uninstall, you are asked whether to remove it (default: preserve).

## Troubleshooting

- **Missing `.NET 8+ Runtime`:** Install the **x64 .NET 8.0 Runtime** (or newer major version) from Microsoft and re-run Setup. Verify with `dotnet --list-runtimes` that `Microsoft.NETCore.App 8.x` (or `9.x`/`10.x`) appears.
- **C# script compilation fails:** Ensure Visual Studio Build Tools (Roslyn `csc.exe`) or the .NET 8+ SDK is installed; see [SCRIPTING_SDK.md](SCRIPTING_SDK.md).
- **Installer logs:** Check the latest `Setup Log *.txt` file in `%TEMP%`.
- **Graphics startup error:** Confirm your GPU driver supports OpenGL 3.3 Core.

## Building the Installer from Source

With Inno Setup 6 (`ISCC.exe`) installed and `dist/HorizonEngine-v0.32.0/` packaged:

```powershell
powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1
```

To rebuild branding assets or replace an existing setup executable:

```powershell
powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1 -RegenerateAssets -OverwriteExisting
```

Output: `dist/HorizonEngine-0.32.0-Setup.exe`
