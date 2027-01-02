# Horizon Engine — Audio Asset License & Provenance Register

This register tracks all audio assets referenced or generated inside the Horizon Engine workspace. **Do not redistribute any asset marked `Unverified` until its exact source license is confirmed.**

| Asset Name | Location | Creator | Source | License | Attribution Required | Modification Rights | Redistribution Rights | Intended Use | Status |
|---|---|---|---|---|---|---|---|---|---|
| Procedural built-in SFX (`click`, `jump`, `coin`, `hit`, `win`, `lose`) | Generated in `src/Audio/AudioEngine.cpp` | Horizon Engine | Original procedural PCM synthesis | MIT (Horizon Engine) | No | Yes | Yes | UI / gameplay SFX & tests | **Verified (Original)** |
| Procedural vehicle audio placeholders (`idle`, `low`, `mid`, `high`, `exhaust`, `roll`, `screech`, `wind`, `brake`, `shift`, `ind_tick`, `ind_tock`, `handbrake`, `start`) | Generated in `src/Audio/VehicleAudio.cpp` | Horizon Engine | Original deterministic PCM synthesis | MIT (Horizon Engine) | No | Yes | Yes | Built-in backend fallback / placeholder | **Verified (Original Placeholder)** |
| `AudioDeviceProbe` test chord | Generated in `tools/AudioDeviceProbe/AudioDeviceProbe.cpp` | Horizon Engine | Original procedural sine triad | MIT (Horizon Engine) | No | Yes | Yes | Real-device WaveOut verification | **Verified (Original)** |
| Synthesized vehicle audio placeholder set (`19` procedural mono WAV files: engine, exhaust, startup/shutdown, shift, handbrake, indicators, skid, road, brakes, wind) | Local workspace FMOD project directory (not committed to this public repository) | Horizon Engine | Original deterministic synthesis (`3.14 MB`, 44.1 kHz 16-bit mono PCM) | MIT (Horizon Engine) | No | Yes | Yes (WAV source only — generated FMOD `.bank` files subject to FMOD EULA!) | FMOD Studio 2.03.16 vehicle audio placeholders | **Verified (Original Placeholder)** |
| `mixkit-crickets-and-insects-in-the-wild-ambience-39.wav` | `Game assets/` | Unknown (filename suggests Mixkit) | Unverified external file (no RIFF `INFO` license metadata) | Unverified — verify on mixkit.co | Unknown | Unknown | **Unverified — do NOT redistribute yet** | Ambient forest audio test | **Unverified** |
| `freesound_community-car-crash_ext-6388.mp3` | `Game assets/` | Unknown (filename suggests Freesound) | Unverified external file (no ID3 license tag) | Unverified — verify exact CC license on freesound.org | Unknown | Unknown | **Unverified — do NOT redistribute yet** | Impact SFX test | **Unverified** |
| `freesound_community-tire-roll-66552.mp3` | `Game assets/` | Unknown (filename suggests Freesound) | Unverified external file (no ID3 license tag) | Unverified — verify exact CC license on freesound.org | Unknown | Unknown | **Unverified — do NOT redistribute yet** | Tyre roll audio reference | **Unverified** |
| `Loud_tire_screech_du_#2-1798443864548.mp3` | `Game assets/` | Unknown | Unverified external file | Unverified | Unknown | Unknown | **Unverified — do NOT redistribute yet** | Tyre screech reference | **Unverified** |

## FMOD Example Media Policy
- FMOD Studio / FMOD Engine example banks, audio samples, and projects are **NOT** included in this repository and **must NOT** be redistributed without explicit permission from Firelight Technologies Pty Ltd.
- When authoring real vehicle audio banks in FMOD Studio (including realistic multi-sample tyre screech recordings), record every sample's exact source URL, creator, license, and attribution here before bundling.
