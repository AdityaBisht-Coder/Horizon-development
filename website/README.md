# Horizon Engine — Official Website (`website/`)

Fully static React + TypeScript + Vite website for **Horizon Engine v0.32.0**.

## Pages

- **Home** — Hero, illustrative Horizon Studio workspace graphic (clearly labeled as a CSS schematic, not a screenshot), core pillars, editor/rendering/scripting/physics highlights, examples, latest release, and GitHub CTA.
- **Features** — All 10 categories distinguishing **Implemented**, **Partial / Scoped**, and **Planned** capabilities honestly against v0.32.0 source code.
- **Download** — Local static download links for `HorizonEngine-0.32.0-Setup.exe` (2.50 MB, SHA-256 verified) and the Official PDF Handbook (57 pages), system requirements, release notes, **Previous Releases Archive** (`v0.31.0` and `v0.30.0`), source/GitHub links, and expandable FAQ.
- **Documentation** — Sidebar documentation portal with live client-side search covering Getting Started, Installation, First Project, Horizon Studio Editor, Projects & Export, Rendering & Physics, C++ Development, C# Scripting SDK, Troubleshooting, and API Reference, with copy-to-clipboard code blocks.
- **Showcase** — Only real repository example projects (`SkyCollectorCS` and `FirstPlayable`).
- **Roadmap** — Completed milestones (`v0.21–v0.32.0`) plus planned targets (`v0.33.0–v0.35.0`) synced directly with `docs/ROADMAP.md` (no fabricated dates).
- **About** — Mission, philosophy, open-source MIT licensing, and contribution links.

## Local Development

```powershell
cd website
npm install
npm run dev
```

## Production Build

```powershell
cd website
npm run build
npm run preview
```

Output is written to `website/dist/` (uses relative `base: './'` and hash routing for zero-config static hosting).

## Deployment

Upload `website/dist/` to any static host (GitHub Pages, Netlify, Cloudflare Pages, Vercel, or any HTTP server). No backend is required.

> **Note on bundled artifacts:** `website/public/downloads/` contains read-only copies of `HorizonEngine-0.32.0-Setup.exe`, `HorizonEngine-Official-Documentation-v0.32.0.pdf`, `HorizonEngine-0.31.0-Setup.exe`, and `HorizonEngine-Official-Documentation-v0.31.0.pdf` copied from `../dist/` without modifying the original engine build outputs. Before deploying publicly, verify file hosting limits or update URLs in `src/data/site.ts` to point to your published GitHub Release assets.
