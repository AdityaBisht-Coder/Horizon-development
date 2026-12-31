# FMOD Licensing Review — Horizon Engine Phase 4.2

> **Disclaimer:** This document is a technical engineering review of publicly published FMOD licensing documentation, **not legal advice**. No legal agreements have been accepted, no projects have been registered, and no licensing commitments have been made on behalf of the developer or Horizon Engine.

**Review Date:** 2026-12-29  
**Reviewed Sources:**
- https://www.fmod.com/licensing
- https://www.fmod.com/legal
- https://www.fmod.com/docs/api/studio-guide.html

---

## 1. Software Classification

FMOD is **proprietary commercial audio middleware** developed by Firelight Technologies Pty Ltd (a subsidiary of Bose Corporation). It is **not open source**.

FMOD consists of two separately governed components:
1. **FMOD Studio** — desktop authoring application used by sound designers to create banks/events.
2. **FMOD Engine (Core + Studio API SDK)** — C/C++ headers, import libraries, and runtime binaries (`fmod.dll`, `fmodstudio.dll`, logging variants `fmodL.dll`, `fmodstudioL.dll`, etc.).

---

## 2. Verified Official Terms Summary

| Topic | Verified Official Policy |
|---|---|
| **FMOD Studio Authoring Tool** | Free to use for authoring projects; **may NOT be redistributed** in any form with Horizon Engine or games. |
| **FMOD Engine (Free Indie License)** | Available for projects with total development budget **under $600k USD** AND gross annual revenue **under $200k USD**. Requires registering the individual game/project on the user's FMOD profile. |
| **FMOD Engine (Paid Commercial Tiers)** | Indie / Basic / Premium per-project fees apply when budget or revenue thresholds exceed the Free Indie limits. |
| **Non-Commercial / Hobbyist / Student** | Free to use for personal, educational, or non-monetized projects, subject to attribution and EULA product restrictions. |
| **SDK Access** | Requires a registered FMOD account at https://www.fmod.com/download. |
| **Source Code Access** | Not included; requires a separate custom source-code agreement with FMOD sales. |
| **Game Engines / Middleware / Toolsets** | **Restricted:** Standard FMOD EULA licenses redistribution as part of an **individual end-user Product (game/application)**, **NOT** as part of a standalone game engine, middleware layer, toolset, or template redistributed for third parties to build their own products. |

---

## 3. Mandatory Attribution Requirements

Any product that redistributes FMOD Engine runtime binaries under standard licensing (including the Free Indie tier) must:
1. **Credit Line:** Display text referencing both FMOD Studio and Firelight Technologies Pty Ltd (e.g., `"Audio Engine: FMOD Studio by Firelight Technologies Pty Ltd"` or `"Made using FMOD Studio by Firelight Technologies Pty Ltd"`) in credits, an alternate screen, or accompanying documentation if no UI credit screen exists.
2. **Startup Logo:** Display the official **FMOD logo on screen during application startup**, prior to user interaction, for a readable duration — unless a paid **logo waiver** is purchased through FMOD sales.

---

## 4. Horizon Engine Specific Assessment

### Open-Source & General-Purpose Engine Impact
Horizon Engine is an **MIT-licensed, general-purpose open-source game engine** distributed to third-party developers, **not a single registered game**.

| Activity | Status Under Standard Published Terms |
|---|---|
| Writing optional C++ backend wrapper code (`FmodAudioBackend.cpp`) that compiles only when the end user supplies their own FMOD SDK | **Permissible** — contains only Horizon-authored code, no FMOD headers, no FMOD SDK libraries, no FMOD DLLs, and no FMOD example media. |
| Committing FMOD SDK headers, `.lib`, or `.dll` files into the Horizon Engine Git repository | **NOT permissible** without explicit written authorization from Firelight Technologies. |
| Bundling `fmod.dll` / `fmodstudio.dll` inside the public Horizon Studio Windows installer (`HorizonEngine-*-Setup.exe`) | **NOT permissible** under standard Indie/Free Indie EULA — requires written middleware/engine agreement. |
| Redistributing FMOD Studio authoring tool or FMOD example banks/audio media | **NOT permissible.** |
| Individual developer building *their own game* (e.g., Horizon Drive) locally with their own registered FMOD SDK | **Governed by that developer's own FMOD license** (must register project & follow attribution/logo rules). |

---

## 5. Required Written Clarification from Firelight Technologies

Before Horizon Engine ever bundles, caches, distributes, or pre-links any FMOD binaries or headers, written confirmation must be obtained from FMOD sales/legal (`sales@fmod.com` / https://www.fmod.com/contact) covering:
1. Whether Horizon Engine may distribute an **optional source-only C++ integration** (`HORIZON_ENABLE_FMOD=OFF` by default) pointing to user-installed SDKs.
2. Whether a **custom engine / middleware integration agreement** is required if future releases wish to ship optional FMOD runtime DLLs or prebuilt FMOD plugins.
3. Clarification on **MIT open-source repository compatibility** and whether end-user games built with Horizon Engine may individually register under Free Indie / Commercial tiers.
4. Whether **FMOD Studio project templates** (XML metadata authored from scratch with zero FMOD example audio) may be included in the engine repository.
5. Exact **startup logo and credit requirements** for engines vs exported end-user games.

---

## 6. Decision for Phase 4.2

- **Built-in `AudioEngine` (MIT / Win32 WaveOut + Media Foundation)** remains the **default and only bundled audio backend**.
- **FMOD integration is strictly opt-in, source-only** (`HORIZON_ENABLE_FMOD=OFF` default, user-provided `HORIZON_FMOD_SDK_ROOT`).
- **Zero FMOD headers, `.lib`, `.dll`, or example media files are downloaded, committed, or packaged.**
- No legal agreements accepted and no FMOD projects registered automatically.
