# Release, Packaging & Installer Guide

This guide documents how public Horizon Engine distributions, Windows installers, branding assets, and the PDF handbook are built and verified.

> **Distribution Policy:** Public Horizon Engine releases are **MIT-licensed** and contain **only** engine source/binaries, permitted third-party notices, and public sample projects (`examples/SkyCollectorCS/`). Proprietary game assets, recordings, and optional local FMOD SDK binaries (`HORIZON_ENABLE_FMOD=OFF` by default) must **never** be bundled in public installers or GitHub releases.

---

## 1. Release Checklist

1. Confirm `include/horizon/Core/Version.hpp` matches the target release (`kVersionString`, currently `"0.39.2"`).
2. Build in Release with **FMOD disabled** for public redistribution:
   ```powershell
   cmake -B build/release_nofmod -DHORIZON_ENABLE_FMOD=OFF
   cmake --build build/release_nofmod --config Release
   ```
3. Build and run all 39 CTest suites:
   ```powershell
   cmake --build build/release --config Release
   ctest --test-dir build/release --output-on-failure
   ```
4. Verify the binary reports the exact expected version:
   ```powershell
   .\build\release_nofmod\Horizon.exe --version
   # Horizon Engine 0.39.2
   ```
5. Package the distribution folder, build the installer, rebuild documentation (when releasing), and record SHA-256 checksums.

---

## 2. Packaging a Portable Distribution (`scripts/package_game.ps1`)

`scripts/package_game.ps1` copies:
- `Horizon.exe`
- `managed/{Horizon.Core.dll, Horizon.Runtime.dll, Horizon.runtimeconfig.json}`
- `scripts/SkyCollectorCS.Scripts.dll`
- `examples/SkyCollectorCS/{SkyCollectorCS.hproj, sky_collector_cs.hscene, *.cs}`
- `README.md`, `CHANGELOG.md`, `BUILDING.md`, `LICENSE`, and `docs/*.md`
- Generated launchers `RunEditor.bat` and `RunSkyCollectorCS.bat`

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package_game.ps1 `
    -BuildDir build/release_nofmod `
    -OutputDir dist/HorizonEngine-v0.39.2
```

> **Known script gaps (verify before running `build_installer.ps1`):**
> - The script's default `-OutputDir` and status banner still reference `v0.34.2`; always pass `-OutputDir dist/HorizonEngine-v0.39.2` explicitly.
> - `scripts/package_game.ps1` currently copies `docs/*.md` non-recursively (subdirectories like `docs/getting-started/` are not copied automatically) and does not copy `THIRD_PARTY_NOTICES.md` or `ATTRIBUTIONS.md`, which `tools/build_installer.ps1` requires. Copy those files into the dist directory manually before compiling the installer until the script is updated.

---

## 3. Generating Installer Branding Assets (`tools/generate_installer_assets.ps1`)

Uses built-in Windows .NET `System.Drawing` (no external dependencies) to render `horizon.ico` and 1×/2× Inno Setup wizard bitmaps in the Horizon Studio palette (Graphite `#16171A`, Dark Charcoal `#1F2126`, Antique Brass `#C59B4E`, Warm Silver `#C8C4BC`).

```powershell
powershell -ExecutionPolicy Bypass -File tools/generate_installer_assets.ps1 `
    -OutputDir installer/assets `
    -Version 0.39.2
```

> Note: The script's default `-Version` parameter is still `0.32.0`, so pass `-Version 0.39.2` explicitly.

---

## 4. Building the Windows Installer (`tools/build_installer.ps1`)

Requires **Inno Setup 6** (`ISCC.exe`, installable via `winget install --id JRSoftware.InnoSetup --exact`).

`tools/build_installer.ps1` validates:
1. Distribution directory exists (`dist/HorizonEngine-v0.39.2` by default).
2. All 18 required files are present (including `Horizon.exe`, `managed/*`, `scripts/SkyCollectorCS.Scripts.dll`, `LICENSE`, `THIRD_PARTY_NOTICES.md`, `ATTRIBUTIONS.md`, and legacy stub targets `docs/EDITOR_GUIDE.md`, `docs/PROJECTS_AND_EXPORT.md`, `docs/RENDERING_AND_PHYSICS.md`, `docs/SCRIPTING_SDK.md`).
3. `Horizon.exe --version` equals `"Horizon Engine <Version>"`.
4. All 5 branding assets exist and are `>= 1024` bytes.
5. Output installer won't be silently overwritten unless `-OverwriteExisting` is passed.

Run:

```powershell
powershell -ExecutionPolicy Bypass -File tools/build_installer.ps1 `
    -Version 0.39.2 `
    -DistDir dist/HorizonEngine-v0.39.2 `
    -OverwriteExisting
```

Output: `dist/HorizonEngine-0.39.2-Setup.exe` (script prints exact byte size, MB, and **SHA-256** checksum).

---

## 5. Rebuilding the PDF Handbook (`documentation/build_handbook.py`)

```powershell
# One-time Python dependencies
py -m pip install --user reportlab pymupdf pillow

# Syntax check
py -m py_compile documentation/build_handbook.py documentation/diagrams/horizon_diagrams.py documentation/content/*.py

# Build handbook PDF
py documentation/build_handbook.py
```

---

## 6. Licensing & Third-Party Notices

- Horizon Engine core: **MIT License** (`LICENSE`).
- Attribution & license inventory: [`THIRD_PARTY_NOTICES.md`](../../THIRD_PARTY_NOTICES.md) and [`ATTRIBUTIONS.md`](../../ATTRIBUTIONS.md).
- Do not redistribute proprietary FMOD DLLs or banks under MIT; users who enable `HORIZON_ENABLE_FMOD=ON` locally must follow FMOD's licensing terms independently.

---

## Related Guides

- [Installation Guide](../getting-started/installation.md)
- [Building from Source](../getting-started/building-from-source.md)
- [Projects & Export](../manual/projects-and-export.md)
- [Testing & CTest](testing-and-ctest.md)
