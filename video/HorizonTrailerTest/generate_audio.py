"""Original 15-second cinematic stereo sound design for Horizon Engine v0.32.0.

Uses only NumPy + standard library (zero paid services or external samples).
Outputs: video/HorizonTrailerTest/assets/horizon_soundtrack.wav (48 kHz, 16-bit PCM stereo).
"""

from __future__ import annotations

import wave
from pathlib import Path
import numpy as np

SAMPLE_RATE = 48000
DURATION = 15.0
OUT_PATH = Path(__file__).resolve().parent / "assets" / "horizon_soundtrack.wav"


def smoothstep(x: np.ndarray) -> np.ndarray:
    c = np.clip(x, 0.0, 1.0)
    return c * c * (3.0 - 2.0 * c)


def env_fade(t: np.ndarray, start: float, peak: float, end: float) -> np.ndarray:
    up = smoothstep((t - start) / max(1e-6, peak - start))
    dn = 1.0 - smoothstep((t - peak) / max(1e-6, end - peak))
    return up * dn


def soft_hit(t: np.ndarray, t0: float, freq_hi: float = 115.0, freq_lo: float = 38.0, decay: float = 0.55, amp: float = 0.35) -> np.ndarray:
    dt = np.maximum(0.0, t - t0)
    mask = (t >= t0).astype(np.float64)
    freq = freq_lo + (freq_hi - freq_lo) * np.exp(-dt * 9.0)
    phase = 2.0 * np.pi * (freq_lo * dt + (freq_hi - freq_lo) / 9.0 * (1.0 - np.exp(-dt * 9.0)))
    body = np.sin(phase) * np.exp(-dt / decay)
    click = np.sin(2.0 * np.pi * 420.0 * dt) * np.exp(-dt / 0.03) * 0.14
    return (body + click) * mask * amp


def brass_tone(t: np.ndarray, t0: float, freq: float, attack: float, decay: float, amp: float = 0.12) -> np.ndarray:
    dt = t - t0
    mask = (dt >= 0.0).astype(np.float64)
    dtc = np.maximum(0.0, dt)
    env = smoothstep(dtc / max(1e-4, attack)) * np.exp(-dtc / decay)
    sig = (
        0.65 * np.sin(2.0 * np.pi * freq * dtc)
        + 0.25 * np.sin(2.0 * np.pi * freq * 2.0 * dtc) * np.exp(-dtc / (decay * 0.7))
        + 0.10 * np.sin(2.0 * np.pi * freq * 3.0 * dtc) * np.exp(-dtc / (decay * 0.45))
    )
    return sig * env * mask * amp


def main() -> None:
    rng = np.random.default_rng(320)
    n = int(SAMPLE_RATE * DURATION)
    t = np.linspace(0.0, DURATION, n, endpoint=False)

    # 1. Warm evolving graphite sub-pad (D1=36.71, A1=55.0, D2=73.42, A2=110.0)
    pad_env = smoothstep(t / 1.8) * (1.0 - smoothstep((t - 13.8) / 1.2))
    lfo = 0.5 + 0.5 * np.sin(2.0 * np.pi * 0.14 * t - 0.5)
    drone_l = (
        0.24 * np.sin(2.0 * np.pi * 36.71 * t)
        + 0.16 * np.sin(2.0 * np.pi * 55.00 * t + 0.03 * np.sin(2.0 * np.pi * 0.21 * t))
        + 0.10 * (0.5 + 0.5 * lfo) * np.sin(2.0 * np.pi * 73.42 * t)
        + 0.06 * lfo * np.sin(2.0 * np.pi * 110.00 * t)
    ) * pad_env
    drone_r = (
        0.24 * np.sin(2.0 * np.pi * 36.71 * t + 0.12)
        + 0.16 * np.sin(2.0 * np.pi * 55.14 * t)
        + 0.10 * (0.5 + 0.5 * lfo) * np.sin(2.0 * np.pi * 73.30 * t + 0.4)
        + 0.06 * lfo * np.sin(2.0 * np.pi * 110.22 * t + 0.2)
    ) * pad_env

    # 2. Filtered noise shimmer (opening particles 0-3s & showcase air 6-10s)
    noise_l = rng.standard_normal(n)
    noise_r = rng.standard_normal(n)
    # Simple moving-average low-pass for warm airy texture
    kernel = np.ones(48, dtype=np.float64) / 48.0
    air_l = np.convolve(noise_l, kernel, mode="same")
    air_r = np.convolve(noise_r, kernel, mode="same")
    air_env = 0.07 * env_fade(t, 0.0, 2.2, 4.2) + 0.05 * env_fade(t, 5.6, 8.2, 10.2)
    riser_env = 0.12 * smoothstep((t - 1.2) / 1.8) * (1.0 - smoothstep((t - 3.0) / 0.12))
    riser2_env = 0.10 * smoothstep((t - 12.1) / 0.9) * (1.0 - smoothstep((t - 13.0) / 0.12))
    # Subtle upward sine riser
    riser_tone = (
        0.055 * np.sin(2.0 * np.pi * (90.0 + 38.0 * ((t - 1.2) ** 2)) * np.maximum(0.0, t - 1.2))
        * ((t >= 1.2) & (t < 3.05))
        * smoothstep((t - 1.2) / 1.6)
        * (1.0 - smoothstep((t - 2.95) / 0.10))
    )

    left = drone_l + air_l * (air_env + riser_env + riser2_env) + riser_tone
    right = drone_r + air_r * (air_env + riser_env + riser2_env) + riser_tone * 0.92

    # 3. Musical cues matched strictly to timeline beats
    # 0.2s opening brass shimmer chord
    for freq, amp, pan in [(293.66, 0.055, -0.3), (440.00, 0.045, 0.3), (587.33, 0.032, 0.0)]:
        sig = brass_tone(t, 0.18, freq, attack=0.95, decay=2.4, amp=amp)
        left += sig * (0.65 - 0.35 * pan)
        right += sig * (0.65 + 0.35 * pan)

    # 3.0s tagline hit: BEYOND IMAGINATION.
    hit3 = soft_hit(t, 3.0, freq_hi=125.0, freq_lo=38.0, decay=0.72, amp=0.36)
    left += hit3
    right += hit3
    for freq, amp, pan in [(146.83, 0.09, -0.2), (220.00, 0.07, 0.2), (329.63, 0.042, 0.0)]:
        sig = brass_tone(t, 3.0, freq, attack=0.14, decay=2.6, amp=amp)
        left += sig * (0.6 - 0.3 * pan)
        right += sig * (0.6 + 0.3 * pan)

    # 6.0s - 10.0s 3D showcase subtle metallic arpeggio + tool switch ticks
    hit6 = soft_hit(t, 6.0, freq_hi=105.0, freq_lo=42.0, decay=0.50, amp=0.26)
    left += hit6
    right += hit6
    arp_notes = [293.66, 369.99, 440.00, 587.33, 440.00, 369.99, 329.63, 440.00]
    for i, f in enumerate(arp_notes):
        t_note = 6.15 + i * 0.48
        pan = -0.35 if (i % 2 == 0) else 0.35
        sig = brass_tone(t, t_note, f, attack=0.02, decay=0.52, amp=0.055)
        left += sig * (0.6 - 0.35 * pan)
        right += sig * (0.6 + 0.35 * pan)
    # Subtle tool ticks at Rotate (7.33s) and Scale (8.66s)
    for t_tick in (7.33, 8.66):
        tk = brass_tone(t, t_tick, 880.0, attack=0.005, decay=0.09, amp=0.05)
        left += tk * 0.7
        right += tk * 0.7

    # 10.0 - 13.0s kinetic tech hits (C++20, OPENGL 3.3, C# SCRIPTING, FREE & OPEN SOURCE)
    pillar_freqs = [293.66, 329.63, 369.99, 440.00]
    for i, pf in enumerate(pillar_freqs):
        tp = 10.0 + i * 0.75
        h = soft_hit(t, tp, freq_hi=135.0, freq_lo=44.0, decay=0.34, amp=0.30)
        ch = brass_tone(t, tp, pf, attack=0.015, decay=0.65, amp=0.075)
        left += h + ch * (0.85 if i % 2 == 0 else 0.65)
        right += h + ch * (0.65 if i % 2 == 0 else 0.85)

    # 13.0s final logo reveal: rich warm D-major chord resolution
    hit13 = soft_hit(t, 13.0, freq_hi=145.0, freq_lo=36.0, decay=1.15, amp=0.40)
    left += hit13
    right += hit13
    final_chord = [
        (73.42, 0.14, 0.0),
        (110.00, 0.11, -0.25),
        (146.83, 0.10, 0.25),
        (185.00, 0.075, -0.4),   # F#3 warm brassy lift
        (220.00, 0.085, 0.4),
        (293.66, 0.06, 0.0),
    ]
    for freq, amp, pan in final_chord:
        sig = brass_tone(t, 13.0, freq, attack=0.06, decay=1.85, amp=amp)
        left += sig * (0.62 - 0.35 * pan)
        right += sig * (0.62 + 0.35 * pan)

    # Smooth master tail fade out over last 0.45s
    master_fade = smoothstep(t / 0.18) * (1.0 - smoothstep((t - 14.52) / 0.48))
    left *= master_fade
    right *= master_fade

    # Gentle soft-clip limiter + normalize to -1.5 dBFS
    left = np.tanh(left * 1.15)
    right = np.tanh(right * 1.15)
    peak = max(1e-6, float(max(np.max(np.abs(left)), np.max(np.abs(right)))))
    gain = 0.84 / peak
    left *= gain
    right *= gain

    stereo = np.stack([left, right], axis=1)
    pcm = np.clip(stereo * 32767.0, -32768.0, 32767.0).astype("<i2")

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(OUT_PATH), "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(pcm.tobytes())

    print(f"Generated audio: {OUT_PATH} ({OUT_PATH.stat().st_size:,} bytes, {DURATION:.2f}s @ {SAMPLE_RATE} Hz stereo)")


if __name__ == "__main__":
    main()
