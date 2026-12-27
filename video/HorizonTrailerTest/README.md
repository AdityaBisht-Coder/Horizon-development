# Horizon Engine v0.32.0 — Cinematic Promotional Video Test

Self-contained 15-second promotional video project (`1920x1080`, `30 FPS`, H.264 + AAC stereo).

## Files

- `HorizonTrailerTest.mp4` — Final rendered 15-second promotional video
- `generate_audio.py` — Editable NumPy synthesizer generating the original stereo soundtrack (`assets/horizon_soundtrack.wav`)
- `render_trailer.py` — Editable Pillow + NumPy + FFmpeg frame renderer
- `assets/horizon_logo.png` — Copy of the official repository emblem (`installer/assets/horizon_logo.png`)
- `assets/horizon_soundtrack.wav` — Generated 48 kHz 16-bit PCM stereo soundtrack
- `previews/` — Representative rendered PNG stills from each beat

## Timeline

- **0–3 s:** Deep graphite background, drifting antique-brass particles, light sweep, and `HORIZON ENGINE` reveal
- **3–6 s:** `BEYOND IMAGINATION.` tagline with subtle perspective horizon lines
- **6–10 s:** Original 3D-inspired viewport showcase (perspective grid, rotating hero geometry, and `Move` → `Rotate` 48-segment rings → `Scale` uniform handle visualization — explicitly labeled as a stylized concept visual because no captured editor screenshots exist in the repository)
- **10–13 s:** Kinetic typography cuts: `C++20`, `OPENGL 3.3`, `C# SCRIPTING`, `FREE AND OPEN SOURCE` (`MIT License` verified in `LICENSE`)
- **13–15 s:** Final logo reveal: `HORIZON ENGINE`, `VERSION 0.32.0`, `horizon-development.pages.dev`

## Re-rendering

Requires Python with `numpy`, `pillow`, and `imageio-ffmpeg` (all free/open-source, zero paid APIs):

```powershell
py video/HorizonTrailerTest/generate_audio.py
py video/HorizonTrailerTest/render_trailer.py
```
