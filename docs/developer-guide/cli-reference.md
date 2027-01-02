# Horizon Engine CLI Reference

This reference documents every command-line flag parsed by `src/main.cpp` in Horizon Engine `v0.39.2`.

> **Important:** `Horizon.exe` parses explicit `--flag value` pairs only. Bare positional project paths (for example `Horizon.exe MyGame.hproj`) are **ignored** and launch the default editor window.

---

## Syntax

```powershell
Horizon.exe [OPTIONS]
```

## Supported Flags

| Flag | Arguments | Default | Behavior |
| --- | --- | --- | --- |
| `--game` | `<path.hproj>` | *(none)* | Sets `standaloneGameMode = true` and opens the project's startup scene directly without editor chrome. |
| `--project` | `<path.hproj>` | *(none)* | Sets `standaloneGameMode = false` and opens the project inside Horizon Studio Editor. |
| `--scene` | `<path.hscene>` | *(none)* | Loads the specified `.hscene` file on startup. |
| `--run-benchmarks` | `<outDir>` | *(none)* | Runs the built-in benchmark suite and exports CSV/JSON reports into `<outDir>`. |
| `--physics` | `horizon \| jolt` | `horizon` | Selects the active physics backend. Any other value prints an error to `stderr` and exits with code `1`. |
| `--version` | *(none)* | — | Prints `Horizon Engine 0.39.2` to `stdout` and exits immediately with code `0`. |

> **Flag notes**
> - Flags that expect a value (`--game`, `--project`, `--scene`, `--run-benchmarks`, `--physics`) only apply when another argument follows them.
> - `--game` and `--project` both set `projectPath`; if both are supplied, the later flag wins.
> - `HORIZON_ENABLE_JOLT` defaults to **`ON`** in CMake builds, while the **runtime default** remains `horizon` unless `--physics jolt` is passed.

---

## Exit Codes

| Code | Meaning |
| --- | --- |
| `0` | Normal exit or `--version` completed successfully. |
| `1` | Invalid `--physics` value, or `Engine::initialize()` failed (for example missing OpenGL 3.3 Core context, invalid project/scene load, or startup failure). |

---

## PowerShell Examples

### Print engine version

```powershell
.\build\release\Horizon.exe --version
# Horizon Engine 0.39.2
```

### Open an example project in the Editor

```powershell
.\build\release\Horizon.exe --project examples\SkyCollectorCS\SkyCollectorCS.hproj
```

### Run a project as a standalone game

```powershell
.\build\release\Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
```

### Run with the Jolt Physics v5.7.0 backend

```powershell
.\build\release\Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj --physics jolt
```

### Open a specific scene directly

```powershell
.\build\release\Horizon.exe --scene examples\FirstPlayable\sky_collector.hscene
```

### Run automated engine benchmarks

```powershell
.\build\release\Horizon.exe --run-benchmarks out\benchmarks\local_run
```

---

## Related Guides

- [Building from Source](../getting-started/building-from-source.md)
- [Profiling & Benchmarks](../manual/profiling-and-benchmarks.md)
- [Physics & Jolt Architecture](../architecture/physics-and-jolt.md)
- [Troubleshooting](../troubleshooting.md)
