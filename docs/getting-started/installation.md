# Windows Installation Guide

[← System Requirements](system-requirements.md) · [Docs Index](../index.md) · Next: [Building from Source](building-from-source.md)

## Option 1 — Official Windows Installer (Recommended)

1. Download **`HorizonEngine-0.39.2-Setup.exe`** and **`checksums-v0.39.2.txt`** from the [v0.39.2 GitHub Release](https://github.com/AdityaBisht-Coder/Horizon-development/releases/tag/v0.39.2).
2. Verify the SHA-256 checksum in PowerShell:
   ```powershell
   Get-FileHash .\HorizonEngine-0.39.2-Setup.exe -Algorithm SHA256
   Get-Content .\checksums-v0.39.2.txt
   ```
3. Launch the installer. Because community releases are currently **unsigned** (no Authenticode certificate), Windows SmartScreen may show an unknown-publisher prompt.
4. Accept the **MIT License** (`LICENSE`).
5. Choose an installation folder (default: `C:\Program Files\Horizon Engine`). Paths with spaces are supported; unrelated non-empty folders are blocked to protect existing files.
6. Select components:
   - **Horizon Studio Editor & Core Runtime** *(required)* — `Horizon.exe`, `RunEditor.bat`, `LICENSE`, `managed/Horizon.{Core,Runtime}.dll`, `managed/Horizon.runtimeconfig.json`.
   - **Example Projects** *(optional)* — `examples/SkyCollectorCS/`, `scripts/SkyCollectorCS.Scripts.dll`, `RunSkyCollectorCS.bat`.
   - **Documentation** *(optional)* — `README.md`, `CHANGELOG.md`, `BUILDING.md`, `docs/`, and the PDF Handbook.
7. Optional tasks: create a Desktop shortcut or associate `.hproj` files with `Horizon.exe --game "%1"`.
8. Click **Install** and optionally launch **Horizon Studio**.

> The public installer ships the **FMOD-free** MIT build of `Horizon.exe` and contains zero proprietary game assets.

## `.NET` Runtime Detection

During setup, the installer checks for an x64 `Microsoft.NETCore.App` major version `>= 8` and `hostfxr.dll` across `HKLM\SOFTWARE\dotnet\Setup\InstalledVersions\x64\sharedhost`, `%DOTNET_ROOT%`, and `%ProgramFiles%\dotnet`. If absent, Setup explains the Runtime-vs-SDK distinction, offers the official Microsoft download link (`https://dotnet.microsoft.com/en-us/download/dotnet/8.0`), and exits cleanly without downloading unverified binaries.

*(For automated packaging tests only, silent installs accept `/ALLOWMISSINGDOTNET`.)*

## Upgrading, Repairing & Uninstalling

- **Upgrade / Repair:** Re-running Setup over an existing install offers upgrade or repair while preserving user projects.
- **Downgrade:** Prompts explicitly for confirmation.
- **Uninstall:** Use **Settings → Apps → Installed apps** or the Start Menu shortcut. User projects under `Documents\Horizon Projects` are **never** deleted; interactive uninstall asks whether to remove `editor_layout.ini` (default: preserve).
- **Logs:** Inno Setup writes `Setup Log *.txt` under `%TEMP%`.

## Option 2 — Build from Source

See [Building from Source](building-from-source.md).
