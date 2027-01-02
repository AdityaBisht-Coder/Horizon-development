# Horizon Engine API Reference (`v0.39.2`)

Welcome to the official API reference portal for **Horizon Engine v0.39.2** (`C++20` native core & `.NET 8+ CoreCLR` managed C# SDK).

---

## Generated API References

| Reference | Tool | Scope | Local Build Output |
| --- | --- | --- | --- |
| **C++20 Native Engine API** | Doxygen (`Doxyfile`) | Public headers under `include/horizon/` (82 headers) | `build/docs/cpp/html/index.html` |
| **C# Managed SDK (`Horizon.Core`)** | DocFX (`docfx/docfx.json`) | `Horizon.Core` namespace (31 public types, XML docs) | `build/docs/csharp/_site/index.html` |

> **Building locally:**
> ```powershell
> # C++ API reference (requires Doxygen; Graphviz dot optional)
> doxygen Doxyfile
>
> # C# API reference (requires .NET 8+ SDK and DocFX)
> docfx docfx/docfx.json
> ```
>
> On GitHub Actions, [`.github/workflows/api-docs.yml`](../../.github/workflows/api-docs.yml) builds both HTML references automatically, verifies XML documentation warnings, and checks generated output links.

---

## C-ABI v4 & Compatibility Notes

Horizon Engine isolates its native C++20 runtime from user C# gameplay scripts through a versioned C-ABI function table (`HorizonNativeApi`, **`kScriptingAbiVersion = 4`** in `include/horizon/Core/Version.hpp`).

- **Entity handles use stable `uint64_t` IDs:** Destroyed IDs are tombstoned in `World` so new entities never reuse old IDs, and native callbacks verify `World::isEntityAlive(id)`.
- **Struct layouts are checked at compile time:** `ScriptInterop.hpp` enforces `static_assert` layout checks on cross-boundary POD structs (`ScriptVec3`, `ScriptFieldInfo`, `ScriptVehicleTelemetry`).
- **Backend independence:** Neither Jolt Physics types nor FMOD Studio types leak into `Horizon.Core` or C-ABI v4. C# `Vehicle` calls dispatch transparently to `--physics horizon` or `--physics jolt`.
- **Backward compatibility:**
  - `HORIZON_SCENE` version **`2`** (reads legacy `1` & `2`)
  - `HORIZON_ASSET_REGISTRY` version **`2`** (reads legacy `1` & `2`)
  - `HORIZON_MATERIAL` version **`1`** (`.hmat`)
  - `managed/Horizon.runtimeconfig.json` targets `net8.0` with `rollForward: LatestMajor`.

---

## Public vs. Internal API Distinction

| Layer | Location | Stability / Guidance |
| --- | --- | --- |
| **Public C++ Headers** | `include/horizon/**/*.hpp` | Primary native API documented by Doxygen (`Renderer.hpp` is tracked separately as a protected baseline file). |
| **Public C# SDK** | `managed/Horizon.Core/*.cs` | Primary managed gameplay scripting API documented by DocFX. |
| **Managed Runtime Host** | `managed/Horizon.Runtime/` | Internal CoreCLR loader & collectible `AssemblyLoadContext` host — not intended for direct calls from game scripts. |
| **Native Implementations** | `src/` | Internal implementation details excluded from Doxygen public API output. |
| **Optional Vendor Middleware** | `external/`, `third_party/`, optional FMOD SDK | Excluded from Horizon public API docs; see `THIRD_PARTY_NOTICES.md`. |

---

## Related Guides & Tutorials

- **Scripting Guide:** [C# Scripting Guide (`Horizon.Core`, ABI v4)](../developer-guide/csharp-scripting.md)
- **Native Architecture:** [Architecture Overview](../architecture/overview.md) · [Scripting ABI v4](../architecture/scripting-abi-v4.md)
- **Tutorials:**
  - [Tutorial 1: Building a C# Collectible Game (`SkyCollectorCS`)](../tutorials/01-collectible-game-cs.md)
  - [Tutorial 2: Importing GLB Models & Authoring PBR `.hmat` Materials](../tutorials/02-glb-and-pbr-materials.md)
  - [Tutorial 3: Audio Playback & Performance Profiling](../tutorials/03-audio-and-profiling.md)
- **CLI & Testing:** [CLI Reference](../developer-guide/cli-reference.md) · [Testing & CTest](../developer-guide/testing-and-ctest.md)
