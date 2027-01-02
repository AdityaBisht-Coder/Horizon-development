# Contributing to Horizon Engine

Thank you for your interest in **Horizon Engine** — a free, open-source (**MIT License**) 3D game engine and desktop editor built with **C++20**, **OpenGL 3.3 Core**, and **.NET 8+ CoreCLR C# scripting (`C-ABI v4`)**.

> **Product Boundary:** Horizon Engine is open source. Proprietary commercial projects built with the engine (such as **Horizon Drive**) and their assets, audio recordings, FMOD banks, maps, and credentials must **never** be committed to this repository.

## Development Setup

See [BUILDING.md](BUILDING.md) for full instructions. In brief:

1. Windows 10/11 (x64) with Visual Studio 2022+ (**Desktop development with C++**), **CMake 3.20+**, and **Git**.
2. Open an **x64 Native Tools Command Prompt for Visual Studio**.
3. Configure and build the pure open-source configuration (`FMOD OFF`, `Jolt ON` by default):
   ```bat
   cmake -S . -B build/release_nofmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF -DHORIZON_ENABLE_JOLT=ON
   cmake --build build/release_nofmod
   ctest --test-dir build/release_nofmod --output-on-failure
   ```
4. For C# scripting changes, install the **.NET 8+ SDK** (or use Roslyn `csc.exe` bundled with Visual Studio Build Tools).

## Branching & Pull Request Workflow

1. Fork the repository and create a descriptive branch from `main` (e.g., `fix/asset-registry-rename`, `docs/rendering-pipeline`, `feat/instancing-culling`).
2. Keep pull requests focused and small — avoid bundling unrelated refactors or formatting churn.
3. Fill out the [Pull Request template](.github/PULL_REQUEST_TEMPLATE.md) clearly explaining **what** changed, **why**, and **how you verified it**.

## Coding & Engineering Standards

- **C++20:** Compile cleanly with zero new warnings under MSVC **`/W4`**.
- **Graphics:** Preserve **OpenGL 3.3 Core** compatibility and integrated-GPU performance (no unguarded OpenGL 4.x-only calls).
- **ABI & Format Compatibility:** Preserve `kScriptingAbiVersion = 4`, `HORIZON_SCENE` v1/v2, `HORIZON_ASSET_REGISTRY` v1/v2, and `HORIZON_PROJECT` v1 compatibility unless explicitly planned and version-bumped.
- **Physics Backends:** Keep Jolt headers (`<Jolt/...>`) isolated inside `src/Physics/Jolt/` (zero leaks into public headers or C#).
- **Audio Backends:** Keep `HORIZON_ENABLE_FMOD=OFF` as the default. Never commit proprietary FMOD SDK headers, libraries, DLLs, or `.bank` files.
- **Testing:** Add headless CTest regression coverage in `tests/` for bug fixes and new subsystems. Do not claim tests pass without actually running them.
- **No Unrelated Bloat:** Never commit `build/`, `dist/`, `node_modules/`, `*.exe`, `*.obj`, `*.lib`, `*.dll`, caches, editor layout files (`editor_layout.ini`), or private game assets.

## Documentation Contributions

- Verify every API signature, CLI flag, CMake option, format version, and limitation directly against the source tree before documenting it.
- Keep `README.md`, `BUILDING.md`, `docs/`, and `documentation/content/*.py` consistent with `include/horizon/Core/Version.hpp`.
- Run `py -m py_compile documentation/build_handbook.py documentation/content/*.py` if you edit handbook sources.

## Reporting Bugs & Suggesting Features

Use the GitHub issue templates:
- **Bug Report:** Include Horizon version (`Horizon.exe --version`), Windows version, GPU/driver, physics/audio backend, steps to reproduce, and logs.
- **Feature Request:** Describe the problem you're solving and verify whether it fits Horizon Engine's lightweight OpenGL 3.3 Core philosophy.

## Licensing

By contributing to Horizon Engine, you agree that your contributions are licensed under the project's **[MIT License](LICENSE)**.
