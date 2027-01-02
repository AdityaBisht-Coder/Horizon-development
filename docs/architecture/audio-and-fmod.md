# Audio Architecture & FMOD Integration

[← Physics & Jolt](physics-and-jolt.md) · [Docs Index](../index.md) · Next: [Animation System](animation-system.md)

## Hybrid Backend Abstraction (`IAudioBackend`)

Defined in `include/horizon/Audio/AudioBackend.hpp` with **zero FMOD types or headers in public APIs**:

| Backend | Compile Flag | Default | Status |
| --- | --- | --- | --- |
| **`BuiltInAudioBackend`** (`AudioEngine`) | Always compiled | **ON / Default** | **Implemented** |
| **`FmodAudioBackend`** (FMOD Studio API) | `HORIZON_ENABLE_FMOD` (Win x64 only) | **`OFF`** | **Implemented (Optional Local SDK — NOT bundled)** |

Callers must explicitly opt in to `allowFallbackToBuiltIn`; missing FMOD SDK/banks report explicit errors instead of silently swapping backends.

## Built-In Audio Engine (`include/horizon/Audio/AudioEngine.hpp`)

- **32-voice stereo 44.1 kHz WaveOut software mixer (`winmm`)** supporting simultaneous voices, looping, pitch resampling (`0.1×–4.0×`), pause/resume/stop, voice stealing, and `tanh` soft limiting.
- **3D Spatial Audio:** Distance attenuation and equal-power stereo panning relative to the listener basis.
- **Channels:** Independent `SFX`, `Music`, and `UI` channel volumes & mute flags layered under master volume (`0.7` default).
- **Built-in Synthesized Clips:** `click`, `jump`, `coin`, `hit`, `win`, `lose` (zero external files required).
- **Supported File Formats (`loadAudioFile()`):**
  - **`.wav`** — Built-in PCM parser (cross-platform).
  - **`.mp3`, `.m4a`, `.aac`, `.wma`, `.flac`** — **Windows Media Foundation** (`mfplat`, `mfreadwrite`, `mfuuid`) on Win32; explicit error on non-Windows.
  - **Not implemented:** `.ogg` decoding and DSP reverb.
- **Headless Mode:** `AudioEngine::initialize(headless=true)` mixes deterministically without opening an OS audio device (used by CTest).

## Optional FMOD Studio Adapter (`HORIZON_ENABLE_FMOD`)

- Proprietary middleware — **never bundled** in this repository or public Windows installers.
- Build locally with `-DHORIZON_ENABLE_FMOD=ON -DHORIZON_FMOD_SDK_ROOT="<path>"` after reviewing licensing obligations.
- `AudioBackendDiagnostics` and `AudioEventDiagnostic` expose real vs. virtual voice counts, audibility, bus gains, and RMS/peak signal checks (distinguishing `PLAYING` state from actual audible output).
- See existing deep-dive docs:
  - [FMOD Licensing Review](../audio/FMOD_LICENSING_REVIEW.md)
  - [FMOD Integration Design](../audio/FMOD_INTEGRATION_DESIGN.md)
  - [Audio Asset Licenses](../audio/AUDIO_ASSET_LICENSES.md)
