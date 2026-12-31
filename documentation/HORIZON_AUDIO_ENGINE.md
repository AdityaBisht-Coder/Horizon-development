# Horizon Engine — Audio Engine (`v0.37.5`)

**Header:** [AudioEngine.hpp](file:///C:/Users/msbis/OneDrive/Desktop/ProjectHorizon/include/horizon/Audio/AudioEngine.hpp)  
**Source:** [AudioEngine.cpp](file:///C:/Users/msbis/OneDrive/Desktop/ProjectHorizon/src/Audio/AudioEngine.cpp)

## Architecture

In `v0.37.4`, Horizon Engine replaced single-voice WinMM `PlaySoundA` with a **32-voice stereo 44.1 kHz 16-bit PCM software mixer** (`waveOut` backend on Windows, zero external downloads, zero paid/copyleft dependencies) paired with **Windows Media Foundation** decoding (`IMFSourceReader`, OS-bundled libraries: `mfplat`, `mfreadwrite`, `mfuuid`, `ole32`).

### Supported Formats
- **`.wav`** (all platforms): Built-in 8/16-bit PCM mono/stereo RIFF/WAVE parser.
- **`.mp3`, `.m4a`, `.aac`, `.wma`, `.flac`** (Windows 10/11): Decoded via Media Foundation to 16-bit PCM.

### Capabilities
- **Up to 32 simultaneous voices** with voice stealing and `tanh` soft limiting.
- **Per-voice controls:** Volume (`0..1`), pitch resampling (`0.1×–4.0×`), looping, pause, resume, stop.
- **Channels:** `SFX`, `Music`, `UI` with independent volume & mute flags plus master volume & mute.
- **3D Positional Audio:** `setListener(pos, forward, up)`, `playClip3D(...)`, and `setVoicePosition(...)` with inverse-square distance attenuation (`minDistance`..`maxDistance`) and equal-power stereo panning.
- **Headless Mode & Deterministic Testing:** `initialize(true)` loads and mixes clips cleanly without opening an OS audio device; `mixStereoFrames()` advances voices deterministically for automated tests.
- **Memory Management:** Loaded WAV/MP3 clips do **not** retain duplicate `wavBytes` buffers; `unloadClip()` and `clearClips()` safely detach active voices and free PCM memory immediately.

## Example (C++)

```cpp
horizon::AudioEngine audio;
audio.initialize(false);
audio.loadAudioFile("ambience", "assets/audio/crickets.wav");
audio.loadAudioFile("tire_roll", "assets/audio/tire_roll.mp3");
audio.loadAudioFile("screech", "assets/audio/screech.mp3");

auto ambVoice = audio.playClipEx("ambience", 0.4f, horizon::AudioChannel::Music, 1.0f, /*loop=*/true);
auto rollVoice = audio.playClipEx("tire_roll", 0.6f, horizon::AudioChannel::SFX, 1.25f, /*loop=*/true);
audio.setListener(carPos, carForward, {0, 1, 0});
auto screechVoice = audio.playClip3D("screech", wheelPos, 0.8f, horizon::AudioChannel::SFX, 1.0f, false, 2.0f, 40.0f);
```
