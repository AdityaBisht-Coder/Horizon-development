# Horizon Engine v0.32.0 — Official 30-Second Product Trailer

Self-contained production workspace for the official 30-second promotional trailer of **Horizon Engine v0.32.0** (Horizon Interactive).

Every frame showing the Horizon Studio editor, Scene Viewport, Hierarchy, Inspector, gizmos, Profiler, C# Scripting tab, and Graphics & Lighting tab is **100% genuine captured footage** from the real running `dist/HorizonEngine-v0.32.0/Horizon.exe` executable.

## Contents

- `HorizonOfficialTrailer30.mp4` — Final 30.00-second `1920×1080` `30 FPS` H.264/AAC MP4 master
- `record_engine.py` — Launches real `Horizon.exe` with `showcase/horizon_showcase.hscene`, drives genuine Win32 mouse interactions (left-click ray picking, RMB orbit, MMB pan, wheel zoom, Move/Rotate/Scale gizmos, bottom drawer tabs), and captures the window via FFmpeg `gdigrab`
- `generate_audio.py` — Synthesizes the original 30.00-second 48 kHz stereo soundtrack (`assets/horizon_trailer_30s.wav`)
- `render_trailer.py` — Composites the real captured footage with minimal intro/outro branding graphics and restrained lower-third overlays
- `showcase/horizon_showcase.hscene` — Authentic `HORIZON_SCENE 2` PBR showcase scene rendered natively by Horizon Engine v0.32.0
- `recordings/raw_showcase.mp4` — Unedited real capture (`1280×720` @ `29.93 fps`, `42.83s`) + `cues.json` + QA stills (`check_*.png`)
- `previews/` — Representative frames from every scene of the final trailer
- `assets/horizon_logo.png` — Official emblem copied from `installer/assets/horizon_logo.png`

## Reproducing

```powershell
# 1. Record real Horizon Engine v0.32.0 footage (requires interactive desktop session)
py video/HorizonOfficialTrailer30/record_engine.py

# 2. Generate original 30s 48 kHz stereo soundtrack
py video/HorizonOfficialTrailer30/generate_audio.py

# 3. Composite & encode final 1920x1080 30 FPS MP4
py video/HorizonOfficialTrailer30/render_trailer.py
```

*Note:* The raw capture is recorded at `1280×720` (Horizon Engine's default window size, fitting cleanly inside the `1440×900` host display) and cleanly Lanczos-upscaled to `1920×1080` in the final MP4 master.
