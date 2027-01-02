# Tutorial 3: Audio Playback & Performance Profiling

In this tutorial you will play built-in and file-backed audio through Horizon Engine's default 32-voice stereo mixer, trigger sounds from C#, monitor real-time CPU/GPU/physics metrics in the **Profiler** tab, and run automated CLI benchmarks.

---

## Part 1: Audio Playback (Built-in Backend)

Horizon Engine's default audio engine (`AudioEngine`) is a built-in **32-voice stereo 44.1 kHz** Win32 WaveOut (`winmm`) software mixer featuring 3D spatial attenuation/panning, pitch scaling (`0.1×–4.0×`), looping, `tanh` soft limiting, and independent `SFX`, `Music`, and `UI` channels.

### Supported audio formats

- **Built-in procedural clips (zero files required):** `"click"`, `"jump"`, `"coin"`, `"hit"`, `"win"`, `"lose"`.
- **File formats:**
  - `.wav` (native loader)
  - On Windows via Win32 Media Foundation (`mfplat.lib`, `mfreadwrite.lib`, `mfuuid.lib`): `.mp3`, `.m4a`, `.aac`, `.wma`, `.flac`.
  - **Not supported:** `.ogg` (convert to `.wav` or `.flac`/`.m4a`).

### Playing audio from C#

Use `Horizon.Core.Audio` with an explicit `AudioChannel` (`SFX`, `Music`, or `UI`):

```csharp
using Horizon.Core;

namespace GameScripts
{
    public class SoundCueExample : GameBehaviour
    {
        public override void Update(float deltaTime)
        {
            if (Input.GetKeyDown(KeyCode.E))
            {
                Audio.Play("click", 0.7f, AudioChannel.UI);
            }
            if (Input.GetKeyDown(KeyCode.Space))
            {
                Audio.Play("jump", 0.8f, AudioChannel.SFX);
            }
        }
    }
}
```

To test a `.wav` (or Windows-supported `.mp3`/`.m4a`/`.aac`/`.wma`/`.flac`) clip visually without scripting, select it in the **Asset Browser** and use the built-in preview player in the right-hand **Info & Preview** pane.

> **Optional FMOD Studio backend:** Public builds ship with `HORIZON_ENABLE_FMOD=OFF` and require no proprietary audio SDK. See [Audio & FMOD Architecture](../architecture/audio-and-fmod.md) if you enable a local FMOD SDK build.

---

## Part 2: Live Profiling in Horizon Studio

Open the **Profiler** tab in the bottom drawer (`Ctrl+3`). Horizon collects a rolling frame history (`kMaxHistoryCapacity = 360`) across three domains:

### 1. Render Stats (`RenderStats`)
- `cpuSubmitMs` — CPU time submitting draw commands.
- `gpuShadowMs`, `gpuMainMs`, `gpuFrameMs` — non-nested asynchronous `GL_TIME_ELAPSED` timings from `GpuTimerRing` (`kRingSize = 4`).
- `culledObjects` — objects rejected by Gribb–Hartmann frustum culling.
- `instancedDrawCalls` & `lodCounts[4]` — instancing and LOD distribution (`kMaxLodLevels = 4`).
- `droppedPointLights` — enabled point lights beyond the active cap (4 on Medium, 8 on High). Watch this counter if lights seem missing!

### 2. Physics Stats (`PhysicsStats`)
- `totalBodies`
- `broadphaseCandidatePairs` vs. `allPairsBaseline` (shows spatial-hash grid effectiveness on the built-in backend)
- `narrowphaseTests` & `collisionsDetected`
- `stepTimeMs`

### 3. Quick Optimization Workflow
1. Toggle between **Low**, **Medium**, and **High** quality presets and compare `gpuShadowMs` and `gpuMainMs`.
2. If `droppedPointLights > 0`, lower the number of simultaneous enabled point lights or switch to **High** (8-light cap).
3. If `broadphaseCandidatePairs` grows close to `allPairsBaseline`, check for oversized colliders or evaluate `--physics jolt`.

---

## Part 3: Automated CLI Benchmarks

Horizon includes five reproducible benchmark scenarios (`Empty`, `Locomotive55Mesh`, `LargeObjectCount`, `TextureHeavy`, `MaterialHeavy`) that export CSV and JSON reports:

```powershell
.\build\release\Horizon.exe --run-benchmarks out\benchmarks\my_run
```

Inspect the generated CSV/JSON files in `out\benchmarks\my_run` to compare frame times, draw calls, and GPU pass timings before and after rendering or scene changes.

---

## Related Guides

- [Audio & FMOD Architecture](../architecture/audio-and-fmod.md)
- [Profiling & Benchmarks Manual](../manual/profiling-and-benchmarks.md)
- [CLI Reference](../developer-guide/cli-reference.md)
- [Troubleshooting](../troubleshooting.md)
