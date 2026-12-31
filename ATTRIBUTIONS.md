# Attributions & Product Separation

## Public Open-Source Engine

**Horizon Engine** and **Horizon Studio** are free, open-source software licensed under the **MIT License** (see `LICENSE`). All third-party library licenses are listed in `THIRD_PARTY_NOTICES.md`.

## Product Separation: Horizon Engine vs. Horizon Drive

- **Horizon Engine** (this repository and public installers) is an open-source C++20 / OpenGL 3.3 Core / C# game engine.
- **Horizon Drive** is a **separate, proprietary commercial game project** built using Horizon Engine.

No proprietary Horizon Drive source assets, vehicle models, environment models, audio recordings, FMOD Studio banks, maps, or textures are included in this public repository or in public Horizon Engine installers. Those files are excluded via `.gitignore` and kept strictly separate locally.

## Screenshots & Documentation Assets

Screenshots included in `documentation/assets/`, `website/public/screenshots/`, and the official PDF handbook are genuine captures from **Horizon Studio** and **Horizon Engine** running public engine features and test scenes.

## Reference Example (`SkyCollectorCS`)

The `examples/SkyCollectorCS/` C# reference project uses simple procedural primitives and is distributed with Horizon Engine under the MIT License to demonstrate scripting, transforms, collisions, UI, and game export.
