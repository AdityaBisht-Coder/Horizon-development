# Horizon Engine Official Documentation Handbook — Source

This directory contains the maintainable source for the **Horizon Engine — Official Documentation & Game Development Handbook (PDF)**.

## Structure

- `build_handbook.py` — Two-pass ReportLab PDF compiler (auto-detects version from `include/horizon/Core/Version.hpp`, embeds Windows TrueType `Segoe UI` & `Consolas`, builds clickable TOC & PDF outline bookmarks, syntax-highlights code, and exports `HANDBOOK_SOURCE.md`).
- `diagrams/horizon_diagrams.py` — 10 original vector diagrams styled in the official Horizon Studio palette (`#16171A`, `#1F2126`, `#C59B4E`, `#C8C4BC`).
- `content/part1_intro.py` .. `part8_reference.py` — All 35 structured chapters across 8 parts.
- `assets/horizon_logo.png` — Official Horizon Engine emblem reused from `installer/assets/`.
- `HANDBOOK_SOURCE.md` — Auto-generated complete Markdown source archive mirroring the PDF.

## Prerequisites

```powershell
py -m pip install --user reportlab pymupdf pillow
```

## Regenerating the PDF

From the repository root:

```powershell
py documentation/build_handbook.py
```

Output: `dist/HorizonEngine-Official-Documentation-v<VERSION>.pdf`

## Updating for Future Engine Versions

1. Update `include/horizon/Core/Version.hpp` — `build_handbook.py` detects the version string automatically.
2. Review and update any changed APIs, CLI flags, UI controls, or file formats in `content/*.py` against the actual source code.
3. Regenerate the PDF and run text/visual QA before distributing.
