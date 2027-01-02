# Building from Source (`v0.39.2`)

[← Installation](installation.md) · [Docs Index](../index.md) · Next: [Your First Project](first-project.md)

The canonical, single-source build guide lives in root **[BUILDING.md](../../BUILDING.md)** so maintainers only keep one copy in sync with `CMakeLists.txt`.

## Quick Reference

Open an **x64 Native Tools Command Prompt for Visual Studio** (MSVC C++20 `/W4`, CMake 3.20+, Git):

```bat
:: Public MIT Release build (Jolt ON by default, FMOD OFF)
cmake -S . -B build/release_nofmod -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DHORIZON_ENABLE_FMOD=OFF -DHORIZON_ENABLE_JOLT=ON
cmake --build build/release_nofmod
ctest --test-dir build/release_nofmod --output-on-failure
```

| Topic | See Section in [BUILDING.md](../../BUILDING.md) |
| --- | --- |
| Windows toolchain & OS libraries (`winmm`, Media Foundation) | *Requirements* |
| `HORIZON_ENABLE_JOLT` (`ON`) & `HORIZON_ENABLE_FMOD` (`OFF`) | *CMake Options* |
| Pinned `FetchContent` deps (GLFW `3.4`, ImGui `v1.91.9b`, Jolt `v5.7.0`) | *`FetchContent` Dependencies* |
| Offline builds (`FETCHCONTENT_SOURCE_DIR_*`) | *Offline / Cached `FetchContent` Overrides* |
| Debug build & optional local FMOD SDK build | *Configure & Build (Debug)* / *Optional Local FMOD Studio Build* |
| Installer packaging (`tools/build_installer.ps1`) | *Build the Public Windows Installer* |
| Verified CLI flags (`--physics jolt`, `--run-benchmarks`, etc.) | [CLI Reference](../developer-guide/cli-reference.md) |
