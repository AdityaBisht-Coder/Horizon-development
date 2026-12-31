# Horizon Engine — Public Release, Branding, Website & Distribution Overhaul Report

**Date:** 2026-12-31  
**Project Root:** `C:\Users\msbis\OneDrive\Desktop\ProjectHorizon`  
**Authoritative Engine & Editor Version:** **`0.39.2`** (`CMakeLists.txt`, `include/horizon/Core/Version.hpp`)  
**Licensing:** MIT License (`Horizon Engine` / `Horizon Studio`) — **Horizon Drive** is strictly separated as a proprietary commercial game.  
**Git Operations:** **Zero commits, tags, pushes, or publishes performed.** All changes remain in the working tree/index for manual review.

---

## 1. Deliverable Status Summary

| # | Deliverable | Exact Path | Status |
|---|---|---|---|
| 1 | **Comprehensive `.gitignore`** | `.gitignore` | **Completed & Verified** |
| 2 | **Git Index Cleanup** (`node_modules/`, `__pycache__/`, `test_scene_backup.hscene`) | Git index (`2,386` stale/cache files untracked; local copies preserved) | **Completed & Verified** (`0` proprietary/cache files tracked) |
| 3 | **Third-Party Notices & Product Separation** | `THIRD_PARTY_NOTICES.md`, `ATTRIBUTIONS.md` | **Completed** |
| 4 | **Horizon Studio Editor Branding & About Sync** | `src/Editor/Editor.cpp`, `build/release_nofmod/Horizon.exe` | **Build & CLI Verified** (`Horizon Engine 0.39.2`) |
| 5 | **Official Handbook PDF (`v0.39.2`, 58 pages)** | `dist/HorizonEngine-Official-Documentation-v0.39.2.pdf` | **Built & Verified** (`337,525 B`, SHA-256 `C4FDC7DA...`) |
| 6 | **Editable Handbook Source** | `documentation/HANDBOOK_SOURCE.md`, `documentation/content/*.py` | **Updated** (`90,372 B`, `C-ABI v4`, `v0.39.2`) |
| 7 | **Public Windows Installer (`v0.39.2`, FMOD-free MIT)** | `dist/HorizonEngine-0.39.2-Setup.exe` | **Built & Lifecycle Tested** (`3,545,345 B` / `3.38 MB`, `0` proprietary files, install → `--version` → uninstall clean) |
| 8 | **Release Notes & SHA-256 Checksums** | `dist/ReleaseNotes-v0.39.2.md`, `dist/checksums-v0.39.2.txt` | **Completed** |
| 9 | **Rewritten Root `README.md`** | `README.md` | **Completed** |
| 10 | **Updated Official Website (`v0.39.2`)** | `website/` → `website/dist/` | **Build Verified** (`tsc --noEmit && vite build`, exit `0`, real screenshots + real downloads/checksums) |

---

## 2. Project & Version Audit

- **Authoritative Version:** `0.39.2` (`kVersionMajor=0, kVersionMinor=39, kVersionPatch=2, kVersionString="0.39.2"`, `kEngineTitle="Horizon Engine 0.39.2"`).
- **Scripting ABI:** `kScriptingAbiVersion = 4` (`.NET 8+ CoreCLR` via `hostfxr`).
- **Scene Format:** `kSceneFormatVersion = 2` (v1 compatible).
- **Previous Public Release Baseline:** `0.37.1` (`website/package.json`, `installer/HorizonEngine.iss`, `tools/build_installer.ps1`, `documentation/content/*.py` were all behind at `0.37.1` / `C-ABI v2`).
- **Git Hygiene Discovery:** `website/node_modules/` had **`2,376` tracked files** in Git, plus `9` Python `__pycache__` `.pyc` files and `test_scene_backup.hscene`.
- **Proprietary Content Check:** Zero `Game/`, `Game assets/`, `Audio/`, `prototypes/`, `.glb`, `.bank`, `.fspro`, `.hzc`, or ElevenLabs files were tracked; all are now explicitly blocked in `.gitignore`.

---

## 3. Repository Cleanup & Licensing

- **Untracked via `git rm --cached` (local working files preserved intact):**
  - `website/node_modules/` (`2,376` files)
  - `documentation/content/__pycache__/` (`8` files)
  - `documentation/diagrams/__pycache__/` (`1` file)
  - `test_scene_backup.hscene` (`1` file)
- **`.gitignore` exclusions added:** `/Game/`, `/Game assets/`, `/GameAssets/`, `/GameFiles/`, `/Audio/`, `/prototypes/`, `/HorizonAssetImportTest/`, `/procedural world v2.0/`, `/procedural world v2.0.zip`, `/config/maps/`, `/video/HorizonDriveShowcase60/`, `*.glb`, `*.gltf`, `*.fbx`, `*.blend*`, `*.exr`, `*.hdr`, `*.bank`, `*.fspro`, `*.hzc`, `*.hvaudio`, `*.hveh`, `*.hvanim`, `*.hmap`, `*.hmat`, private dev reports (`ELEVENLABS_*`, `HORIZON_DRIVE_*`, `PHASE_*`), `website/node_modules/`, `website/dist/`, `__pycache__/`, build outputs, logs, and IDE files.
- **Verified local game folders remain intact:** `Game/`, `Game assets/`, and `Audio/` untouched.
- **Legal Docs:** Preserved `LICENSE` (MIT), added `THIRD_PARTY_NOTICES.md` (GLFW, GLAD, Dear ImGui, stb, cgltf, Jolt v5.7.0, .NET runtime, explicit **non-bundled** proprietary FMOD notice), and added `ATTRIBUTIONS.md` (clear **Horizon Engine** vs **Horizon Drive** product separation).

---

## 4. Horizon Studio Editor (`v0.39.2`)

- `src/main.cpp` and `src/Core/Engine.cpp` already dynamically display `kEngineTitle` (`"Horizon Engine 0.39.2"`).
- Updated `Editor::renderAboutPopup()` in `src/Editor/Editor.cpp` to explicitly display:
  - Physics: Built-In rigid bodies | Optional Jolt Physics v5.7.0
  - Audio: Built-In software mixer (optional FMOD adapter not bundled)
  - Scripting: C# (.NET 8+ CoreCLR via `hostfxr`, `C-ABI v4`)
  - Scene Format: `HORIZON_SCENE 2 (v1 compatible)`
  - Open-source MIT license notice + **Horizon Engine vs Horizon Drive** distinction
- Built **`build/release_nofmod/Horizon.exe`** (`HORIZON_ENABLE_FMOD=OFF`) cleanly with **zero errors and zero warnings**. Confirmed `--version` prints **`Horizon Engine 0.39.2`**.

---

## 5. Public Windows Installer (`v0.39.2`)

- Updated `installer/HorizonEngine.iss` and `tools/build_installer.ps1` to `0.39.2`, adding `THIRD_PARTY_NOTICES.md`, `ATTRIBUTIONS.md`, and `docs\HorizonEngine-Official-Documentation-v0.39.2.pdf`.
- Bundled the **FMOD-free MIT public binary** (`build/release_nofmod/Horizon.exe`) — **zero dependency on proprietary FMOD DLLs**.
- **Output:** `dist\HorizonEngine-0.39.2-Setup.exe`
  - **Size:** `3,545,345 bytes` (`3.38 MB`)
  - **SHA-256:** `FC2B8BE184C4707F116BA697C0686B35036CFA28F76A93DA7CBE811A386164BD`
  - **Code signing:** **Unsigned** (no Authenticode certificate configured; stated honestly everywhere).
- **Proprietary content audit:** `0` prohibited files in `dist\HorizonEngine-v0.39.2\` and `0` in the installed directory.
- **Full lifecycle QA test (`%TEMP%\HorizonInstallTest_0392`):**
  - `/VERYSILENT` install → exit `0` (`28` files installed)
  - `Horizon.exe --version` → **`Horizon Engine 0.39.2`**
  - `unins000.exe /VERYSILENT` → exit `0`, directory completely removed (`DIR_EXISTS_AFTER=False`)

---

## 6. Official Documentation Handbook PDF (`v0.39.2`)

- Synced `documentation/build_handbook.py` and all 8 editable chapter modules (`documentation/content/part1_intro.py` .. `part8_reference.py`) from `v0.37.1` / `C-ABI v2` to **`v0.39.2` / `C-ABI v4`**.
- Updated `part7_advanced.py` limitations and roadmap to accurately reflect `v0.38.0` (GPU instancing/culling/LOD), `v0.39.0–v0.39.2` (vehicle physics, optional Jolt v5.7.0, hybrid built-in/optional FMOD audio), and public/proprietary separation.
- **Output:** `dist\HorizonEngine-Official-Documentation-v0.39.2.pdf`
  - **Size:** `337,525 bytes` (`0.32 MB`), **`58` pages**, **`45` TOC entries**
  - **SHA-256:** `C4FDC7DA6116E4A8DCDF82D415FD9D0429EB2E0D6E4A0B1BC721F2778E97C759`
- **Editable source archive:** `documentation/HANDBOOK_SOURCE.md` (`90,372 bytes`)

---

## 7. Official Website (`v0.39.2`)

- Retained existing **Vite + React + TypeScript** architecture and **Graphite `#16171A` / Charcoal `#1F2126` / Antique Brass `#C59B4E` / Warm Silver `#C8C4BC`** visual identity (no generic blue gradients).
- Updated `website/package.json` → `0.39.2` and synced `site.ts`, `features.ts`, `docs.ts`, `roadmap.ts`, and `index.html` to `v0.39.2` / `C-ABI v4`.
- Hero tagline updated to **"Build Beyond Limits."** with accurate `3.38 MB` installer size and real SHA-256 checksums for both `Setup.exe` and the `v0.39.2` PDF Handbook (`0.37.1` moved cleanly into `PREVIOUS_RELEASES`).
- Added **5 real Horizon Studio screenshots** (`website/public/screenshots/`: `editor_v034_populated.png`, `material_editor_v0350.png`, `profiler_v0370.png`, `welcome_screen_v0341.png`, `glb_textured_v0342.png`) and displayed them on `ShowcasePage.tsx` (zero fabricated mockups or Horizon Drive assets).
- Added explicit **Horizon Engine vs. Horizon Drive** separation section on `AboutPage.tsx`, `THIRD_PARTY_NOTICES.md` link, and footer notice.
- **Build:** `npm run build` (`tsc --noEmit && vite build`) exited **`0`** in `6.78s` (`index.html 1.16 kB`, CSS `18.77 kB`, JS `318.75 kB`).

---

## 8. Known Limitations & Unverified Items

- **Interactive GUI click-through QA** of the redesigned website in a headless/live browser and manual GUI editor project creation inside the freshly installed `%TEMP%` copy were not re-run (only CLI `--version` + full silent install/uninstall + TypeScript/Vite build were verified).
- **Installer is unsigned** (no Authenticode certificate).
- **Soft Glow** remains a single-pass threshold lift, built-in physics uses AABBs (Jolt v5.7.0 provides mesh/vehicle physics), Dear ImGui is non-docking, and no `.fbx`/skeletal glTF/`.mp3`/`.ogg` decoders are included.
- **Existing tracked `video/HorizonOfficialTrailer30/` & `video/HorizonTrailerTest/`** trailer files were left untouched (public promotional videos already on `main`/branch; inspect before pushing if you want to prune them).
- **Website deployment & GitHub release upload** intentionally **not performed** (pending your manual review).
