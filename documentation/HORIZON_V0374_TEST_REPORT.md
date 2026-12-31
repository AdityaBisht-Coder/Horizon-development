# Horizon Engine v0.37.4 — Test & Verification Report

**Release Focus:** Multi-Voice Audio Engine (WaveOut + Media Foundation MP3) & CPU/Mesh/Audio Memory Optimisations  
**Branch:** `media/horizon-official-trailer`  
**Date:** 2026-12-28  
**Previous Version:** `0.37.3`  

## Summary of Changes

1. **Multi-Voice Software Audio Mixer (`include/horizon/Audio/AudioEngine.hpp`, `src/Audio/AudioEngine.cpp`)**
   - Replaced single-voice WinMM `PlaySoundA` with a **32-voice stereo 44.1 kHz 16-bit PCM WaveOut software mixer** (zero external downloads, zero copyleft/paid dependencies, uses OS-bundled `winmm.lib`).
   - Added real-time **looping**, **pitch resampling** (linear interpolation, `0.1×–4.0×`), **pause/resume/stop**, **per-voice volume**, **voice stealing**, and **soft limiter** (`tanh`).
   - Added **3D positional audio** (`setListener`, `playClip3D`, `setVoicePosition`) with inverse-square distance attenuation and equal-power stereo panning.
   - Added **Windows Media Foundation** (`IMFSourceReader`, OS-bundled `mfplat`/`mfreadwrite`/`mfuuid`/`ole32`) decoding for **`.mp3`, `.m4a`, `.aac`, `.wma`, `.flac`** via `loadAudioFile()`.
   - Added `unloadClip()`, `clearClips()`, `getTotalClipMemoryBytes()`, and testable `mixStereoFrames()`.
   - Classified `.mp3`, `.m4a`, `.aac`, `.flac`, `.wma` as `AssetType::Audio` in `AssetRegistry.cpp`; updated `Editor.cpp` drag-drop audio handler to use `loadAudioFile()`.
   - Preserved full compatibility with legacy `playClip()`, `loadWavFile()`, `loadWavMemory()`, and `AudioTest`.

2. **Memory Optimisations (`Mesh.hpp/.cpp`, `Texture.hpp`, `Renderer.cpp`, `AssetManager.cpp`, `AudioEngine.cpp`)**
   - Made `Mesh::vertices` (position-only legacy float vector) **lazy (`mutable`)**, eliminating `12 bytes/vertex` of duplicate CPU memory on every interleaved glTF/OBJ mesh (**27.3% lower CPU vertex footprint** when `getVertices()` is unused).
   - Dropped duplicate `AudioClip::wavBytes` buffers for all loaded WAV/MP3 files (~**50% lower CPU audio memory** per loaded clip; retained only for tiny built-in synthesized tones).
   - Added `TextureData::sourcePath`, `cpuPixelsReleased`, `cpuBytes()`, and `releaseCpuPixels()`. `Renderer::resolveTextureId()` now frees redundant CPU RGBA buffers immediately after successful GPU upload for disk-backed textures, while retaining GPU cache entries and metadata safely.

3. **Version Updates**
   - `include/horizon/Core/Version.hpp`: `0.37.4`
   - `CMakeLists.txt`: `project(HorizonEngine VERSION 0.37.4 ...)` + new `AudioAndMemoryV374Test` target

## Build & Test Results

- **Release (`build\release`):** Built cleanly with **0 MSVC `/W4` warnings** — **22/22 CTest passed (100%)** in **21.67 sec** (`AudioAndMemoryV374Test`: **0.49 sec**).
- **Debug (`build\development`):** Built cleanly with **0 MSVC `/W4` warnings** — **22/22 CTest passed (100%)** in **33.84 sec** (`AudioAndMemoryV374Test`: **0.22 sec**).

### Verified Test Coverage in `AudioAndMemoryV374Test`
1. Simultaneous multi-voice mixing (`toneA` looping + `toneB` at `2×` pitch terminating cleanly), pause outputting silence, resume, pitch/volume updates, stop cleanup.
2. 3D positional audio: `+X` source pans strongly to Right channel; source past `maxDistance` attenuates to silence.
3. All **4 real audio files** in `Game assets/` (`mixkit-crickets-...wav` + 3 `.mp3` files) decoded via `loadAudioFile()` with zero duplicate `wavBytes`; 3 played simultaneously and mixed cleanly; `clearClips()` released 100% of clip memory and stopped active voices.
4. `Mesh` eager position duplication eliminated and lazy population verified; `TextureData::releaseCpuPixels()` verified.

*(Note: Real-world process RAM & 1080p GPU benchmarks comparing v0.37.1 → v0.37.5 are measured and reported in `HORIZON_V0375_FINAL_REPORT.md` and `HORIZON_MEMORY_OPTIMISATION.md`.)*
