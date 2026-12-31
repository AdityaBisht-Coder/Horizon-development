# Third-Party Notices

Horizon Engine (MIT License) uses and optionally integrates the following third-party open-source libraries and runtimes. Optional proprietary SDKs are **not** bundled in this repository or in public Horizon Engine installers.

## Bundled / Included Open-Source Components

### 1. GLFW
- **Website:** https://www.glfw.org/
- **License:** zlib/libpng License
- **Usage:** Cross-platform window creation, OpenGL 3.3 Core context management, and keyboard/mouse input.

### 2. GLAD
- **Website:** https://glad.dav1d.de/
- **License:** MIT / Public Domain (generated loader)
- **Usage:** OpenGL 3.3 Core function loading.

### 3. Dear ImGui
- **Website:** https://github.com/ocornut/imgui
- **License:** MIT License
- **Usage:** Horizon Studio editor UI, docking/panel layout, profiler graphs, material editor, and debug overlays.

### 4. stb (`stb_image`, `stb_image_write`)
- **Website:** https://github.com/nothings/stb
- **License:** MIT License / Public Domain (dual-licensed)
- **Usage:** Image decoding (PNG/JPEG/BMP/TGA) and screenshot/image writing.

### 5. cgltf
- **Website:** https://github.com/jkuhlmann/cgltf
- **License:** MIT License
- **Usage:** glTF 2.0 / GLB model, node hierarchy, material, and embedded texture parsing.

### 6. Jolt Physics (v5.7.0)
- **Website:** https://github.com/jrouwe/JoltPhysics
- **License:** MIT License (see `third_party/JoltPhysics_LICENSE.txt`)
- **Usage:** Optional rigid-body, collision mesh, raycast, and wheeled vehicle physics backend.

## External Runtime Requirements (Not Bundled)

### 7. .NET 8+ Shared Runtime / CoreCLR (`hostfxr`)
- **Website:** https://dotnet.microsoft.com/en-us/download/dotnet/8.0
- **License:** MIT License (Microsoft)
- **Usage:** Optional managed C# game scripting host (`C-ABI v4`). Not redistributed inside the Horizon Engine installer.

### 8. FMOD Studio API (Optional, NOT Bundled)
- **Website:** https://www.fmod.com/licensing
- **Status:** **Proprietary — NOT included in this repository, NOT linked into public Windows installers, and NOT redistributed.**
- **Usage:** Horizon Engine includes an optional compile-time adapter (`HORIZON_ENABLE_FMOD=OFF` by default). Users who wish to build with FMOD must obtain and license the SDK directly from Firelight Technologies under FMOD's own license terms. Public releases use Horizon Engine's built-in software audio engine.
