# Horizon Engine — Official Website (`website/`)

Static **React + TypeScript + Vite** website for **Horizon Engine `v0.39.2`** (**Horizon Interactive** — *"Going beyond the horizons."*).

Deployed at [https://horizon-development.pages.dev/](https://horizon-development.pages.dev/).

## Routes (Hash-Routed for Zero-Config Static Hosting)

- `#home` — Hero (real Horizon Studio captures + interactive switcher), 12-subsystem matrix, C# scripting highlight, Horizon Studio gallery, verified architecture diagram, getting started, documentation links, `v0.39.2` release summary, and community links.
- `#features` — Filterable technical feature matrix audited against `v0.39.2`.
- `#download` — `v0.39.2` GitHub Release links (installer, checksums, PDF handbook), release notes, build commands, previous releases archive, and FAQ.
- `#docs` — Searchable documentation portal with direct links to `docs/` guides on GitHub and the PDF handbook.
- `#showcase` — Genuine Horizon Studio captures with lightbox viewer plus `SkyCollectorCS` and `FirstPlayable`.
- `#roadmap` — Completed milestones through `v0.39.2`, active `v0.40.0` modernization focus, and unscheduled targets.
- `#about` — Mission, engineering principles, MIT licensing, governance links, Horizon Engine vs. Horizon Drive distinction, and brand palette.

## Development & Production Build

```powershell
cd website
npm install
npm run dev      # Local dev server
npm run build    # TypeScript check (tsc --noEmit) + Vite production bundle -> dist/
npm run preview  # Preview dist/ locally
```

Uses `base: './'` and hash routing so `website/dist/` deploys cleanly on **Cloudflare Pages** (and any static host) with no backend or SPA rewrite rules required.
