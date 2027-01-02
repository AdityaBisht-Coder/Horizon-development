# Security Policy

## Supported Versions

Security and stability fixes are targeted at the latest published release on `main`:

| Version | Supported |
| --- | --- |
| `0.39.x` (latest) | Yes |
| `< 0.39.0` | No (please upgrade to the latest release) |

## Reporting a Vulnerability

Please **do not** open a public GitHub issue for suspected security vulnerabilities (for example: malformed asset-decoder crashes/memory amplification, path-traversal bypasses in `PathResolver`, unsafe deserialization, or arbitrary code execution vectors).

Instead, report vulnerabilities privately:
1. If GitHub **Private Vulnerability Reporting** is enabled on this repository, use the **Security → Report a vulnerability** form at `https://github.com/AdityaBisht-Coder/Horizon-development/security/advisories/new`.
2. Otherwise, contact the maintainer (`@AdityaBisht-Coder`) privately via GitHub before disclosing details publicly.

Include as much of the following as practical:
- Affected version (`Horizon.exe --version` or commit hash).
- Component / subsystem (e.g., `GltfLoader`, `TextureLoader`, `AssetRegistry`, `ProjectManager`, `ScriptEngine`).
- Minimal reproduction steps or sanitized proof-of-concept file (never send private/proprietary assets or credentials).
- Expected vs. actual behavior and potential impact.

## Security Expectations & Scope

- **In scope:** Horizon Engine C++20 runtime, Horizon Studio editor, asset importers (`.obj`, `.gltf`, `.glb`, `.png`, `.jpg`, `.bmp`, `.tga`, `.ppm`, `.hdr`, `.wav`), `PathResolver`/project loading, scene/registry serialization, `BuildPipeline`, and managed C# interop (`Horizon.Core` / `Horizon.Runtime`).
- **Out of scope:** Third-party proprietary SDKs not distributed by this repository (e.g., FMOD Studio SDK), user-authored C# game scripts running intentionally inside an untrusted project, and the unsigned Windows SmartScreen prompt on community builds.

We aim to acknowledge reports promptly, validate the issue, develop a regression test and fix, and coordinate disclosure responsibly after a release is available.
