# FMOD Studio Hybrid Audio Backend — Integration Design (`v0.39.2` / Phase 4.2)

## 1. Local Environment & SDK Inspection (Updated Phase 4.2.1)

Verified on `2026-12-29`:
- **Installed SDK root:** `C:\Program Files\FMOD SoundSystem\FMOD Studio API Windows`
- **Exact SDK version:** **FMOD Studio API `2.03.16`** (`FMOD_VERSION = 0x00020316`, `FMOD_BUILDNUMBER = 171160`)
- **Architecture:** Windows x64 (`api/core/lib/x64/fmod_vc.lib`, `fmodL_vc.lib`, `fmod.dll`, `fmodL.dll`; `api/studio/lib/x64/fmodstudio_vc.lib`, `fmodstudioL_vc.lib`, `fmodstudio.dll`, `fmodstudioL.dll`)
- **Authoring tool (`FMOD Studio.exe`):** **NOT installed** (`fsbank.exe`, `fsbankcl.exe`, and `FMOD Profiler.exe` are present in `bin/`, but not the Studio authoring GUI).
- **Redistribution policy:** Zero FMOD headers, `.lib`, `.dll`, or example media files are copied into the repository or installer. Run local FMOD-enabled builds by adding the SDK's `api/core/lib/x64` and `api/studio/lib/x64` directories to `PATH`.

### Manual Installation Notes
- **Official download:** https://www.fmod.com/download (free registered FMOD account required).
- CMake accepts either `.../FMOD SoundSystem` or `.../FMOD SoundSystem/FMOD Studio API Windows` via `HORIZON_FMOD_SDK_ROOT` and reads `FMOD_VERSION` directly from `api/core/inc/fmod_common.h`.

---

## 2. Existing Horizon Audio Audit (Phase A3)

| Module | Current Responsibility | Hybrid Role |
|---|---|---|
| `AudioEngine` (`include/horizon/Audio/AudioEngine.hpp`, `src/Audio/AudioEngine.cpp`) | 44.1 kHz 32-voice stereo PCM mixer, WAV/Media Foundation decoder, Win32 WaveOut output (fixed in Phase 4.1), 3D panning/attenuation, headless `mixStereoFrames()`, diagnostics. | **Preserved unchanged** as the default **BuiltIn** backend; wrapped by `BuiltInAudioBackend`. |
| `VehicleAudioController` (`include/horizon/Audio/VehicleAudio.hpp`, `src/Audio/VehicleAudio.cpp`) | `.hvaudio` config, telemetry smoothing, RPM crossfade weights, exhaust/tyre/wind/brake synthesis, Phase 3 lighting indicator tick/tock sync, procedural placeholders. | **Common layer** — gains backend-independent `VehicleAudioParameters` + `IAudioBackend` binding (`bindBackend`/`updateBackend`/`unbindBackend`) alongside full legacy `AudioEngine` API compatibility. |
| `AudioTest`, `AudioAndMemoryV374Test`, `VehicleAudioTest` | Headless deterministic tests for PCM mixing, 3D panning, WAV/MP3 decoding, RPM crossfading. | **Preserved 100%** with zero regressions. |
| `AudioDeviceProbe` | Standalone real-device Win32 WaveOut playback probe. | **Preserved 100%**. |
| `Engine`, `Editor`, `ScriptEngine` (C-ABI v4) | Hold `AudioEngine audio;` and pass `AudioEngine*` internally. | **Unchanged** — zero breaking C-ABI v4 changes. |

---

## 3. Hybrid Architecture

```text
VehicleAudioController (telemetry -> smooth parameters & events; zero per-frame allocs)
        |
        +---> Legacy direct path: AudioEngine (100% backward compatible)
        |
        +---> Backend-independent path: IAudioBackend (no FMOD types leaked)
                    |
                    +-- BuiltInAudioBackend  (default; wraps AudioEngine; always compiled)
                    +-- FmodAudioBackend     (optional; pimpl; compiled when HORIZON_ENABLE_FMOD=ON)
```

### Public Abstraction (`include/horizon/Audio/AudioBackend.hpp`)
- `AudioBackendType`: `BuiltIn` (default), `FMOD`
- `AudioBackendConfig`: type, headless flag, masterVolume, maxChannels, bankDirectory, asynchronousBankLoading, enableLiveUpdate, `allowFallbackToBuiltIn` (default `false` — **never silently falls back when FMOD is explicitly requested**).
- `AudioBackendCapabilities`: capability flags (`supportsEvents`, `supportsBanks`, `supportsParameters`, `supports3D`, `supportsAsyncBankLoad`, `supportsLiveUpdate`, `supportsHeadless`, `compiledIn`).
- `AudioBackendDiagnostics`: backend name/version, output device name, initialized/open/thread/headless/muted state, master volume, loaded banks, active events/voices, WaveOut buffer/frame/peak stats, CPU update µs, error code/message.
- `AudioEventHandle`: Horizon-owned `uint64_t` handle (zero `FMOD::*` types in public headers).
- `IAudioBackend`: minimal common interface covering init/shutdown, banks, clips, events, parameters, 3D attributes, listener, volume/pitch/pause/stop, update, diagnostics.
- `AudioBackendFactory`: `isBackendAvailable()`, `create()`, `createWithPolicy()`.

---

## 4. FMOD Studio Implementation Rules

- **Strict pimpl:** FMOD headers (`fmod_studio.hpp`, `fmod_errors.h`) are included **only** inside `src/Audio/FmodAudioBackend.cpp` under `#ifdef HORIZON_ENABLE_FMOD`.
- **Coordinate System:** Centralized `toFmodVec(const Vec3&)` helper inside `FmodAudioBackend.cpp` mapping Horizon right-handed Y-up (`+X` right, `+Y` up, `-Z` forward) consistently across listener and 3D event attributes.
- **Resource Lifecycle:**
  - Loaded banks stored in a keyed ownership map (prevents duplicate loads).
  - Event instances stored by monotonic `AudioEventHandle` (invalid handles safely ignored; no use-after-release).
  - Shutdown stops/releases all active instances, flushes/unloads banks, then calls `Studio::System::release()` cleanly.
- **Threading:** All public `IAudioBackend` calls execute on the main/game thread. FMOD runs its own internal mixer and async bank/sample-load threads (`FMOD_STUDIO_LOAD_BANK_NONBLOCKING`). No custom Horizon audio thread is added.
- **Update Ordering:** Listener and event 3D attributes and parameters are updated **before** `studioSystem->update()` to avoid 1-frame positional lag.
- **Missing SDK / Missing Banks:**
  - `HORIZON_ENABLE_FMOD=ON` without valid SDK fails loudly at CMake configure time.
  - Selecting `AudioBackend = FMOD` in a build with `HORIZON_ENABLE_FMOD=OFF` returns explicit error (no silent fallback unless `allowFallbackToBuiltIn = true`).
  - Missing `.bank` files return explicit `FMOD_RESULT` / file-not-found diagnostics without crashing or silently playing unrelated sounds.

---

## 5. Vehicle Event & Parameter Convention

### Event Paths
| Event Path | Purpose | Lifetime |
|---|---|---|
| `event:/Vehicle/Engine` | RPM-crossfaded engine layers (idle/low/mid/high) | Persistent loop |
| `event:/Vehicle/Exhaust` | Exhaust character & throttle/overrun | Persistent loop |
| `event:/Vehicle/Tyre/Rolling` | Speed & surface-dependent rolling noise | Persistent loop |
| `event:/Vehicle/Tyre/Screech` | Slip-driven tyre scrub/squeal | Persistent loop |
| `event:/Vehicle/Road/Wind` | High-speed aerodynamic wind rush | Persistent loop |
| `event:/Vehicle/Effects/Brake` | Moving brake friction | Persistent loop |
| `event:/Vehicle/Effects/GearShift` | Gear change mechanical event | One-shot |
| `event:/Vehicle/Effects/Handbrake` | Handbrake ratchet/engage | One-shot |
| `event:/Vehicle/Effects/Indicator` | Turn signal/hazard relay click (Phase 3 synced) | One-shot |

### Parameters
| Name | Range | Units | Default | Source |
|---|---|---|---|---|
| `RPM` | `400..9000` | RPM | `900` | Jolt telemetry (smoothed) |
| `EngineLoad` | `0..1` | normalized | `0.1` | Throttle & RPM delta |
| `Throttle` | `0..1` | normalized | `0` | Driver input (smoothed) |
| `Gear` | `-1..8` | integer | `1` | Jolt transmission (`-1=R, 0=N`) |
| `Speed` | `0..300` | km/h | `0` | Jolt speed (smoothed) |
| `SlipAngle` | `0..90` | degrees | `0` | Max absolute wheel slip angle |
| `SlipAmount` | `0..2` | saturation | `0` | Max combined-slip saturation |
| `SurfaceType` | `0..4` | enum | `0` | `DryAsphalt/WetAsphalt/Gravel/Dirt/Grass` |
| `BrakeAmount` | `0..1` | normalized | `0` | Service brake input |
| `CameraDistance` | `0..200` | meters | `7` | Distance from listener to vehicle |

---

## 6. Tyre Screech Fix (Phase D4)

The Phase 4 procedural screech placeholder combined raw noise with a prominent `1180 Hz` dual-sine tone (`+ 0.45 * 1746 Hz`), producing an unpleasant sustained whine. For Phase 4.2:
- Removed the harsh `1180/1746 Hz` sine oscillator.
- Replaced with a **band-passed rubber-scrub noise model** (dual-stage low-pass/high-pass shaping + subtle low-frequency amplitude wobble to prevent sterile looping + gentle `680 Hz` soft body resonance capped low).
- Added smoother progressive saturation onset (`satFactor = clamp((sat - 0.62) / 0.90)` squared), speed gate (`> 1.5 m/s`), surface scaling, and lower peak ceiling (`0.48`) with slower release smoothing so screech never blasts or sustains harshly.
- Steering input alone **never** triggers screech.
- Clearly marked as a **procedural placeholder** (not claimed as a real recording).
