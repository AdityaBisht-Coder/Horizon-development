"""Original 30.00-second cinematic electronic soundtrack for Horizon Engine v0.32.0
Official Product Trailer (Horizon Interactive).

Synthesized purely with NumPy + Python stdlib (48 kHz, 16-bit PCM stereo).
No copyrighted audio, no paid APIs, no external samples.

Output: video/HorizonOfficialTrailer30/assets/horizon_trailer_30s.wav
"""

from __future__ import annotations

import wave
from pathlib import Path
import numpy as np

SAMPLE_RATE = 48000
DURATION = 30.0
OUT_PATH = Path(__file__).resolve().parent / "assets" / "horizon_trailer_30s.wav"


def smoothstep(x: np.ndarray) -> np.ndarray:
    c = np.clip(x, 0.0, 1.0)
    return c * c * (3.0 - 2.0 * c)


def env_fade(t: np.ndarray, start: float, peak: float, end: float) -> np.ndarray:
    return smoothstep((t - start) / max(1e-6, peak - start)) * (1.0 - smoothstep((t - peak) / max(1e-6, end - peak)))


def soft_hit(t: np.ndarray, t0: float, f_hi: float = 130.0, f_lo: float = 36.0, decay: float = 0.65, amp: float = 0.36) -> np.ndarray:
    dt = np.maximum(0.0, t - t0)
    mask = (t >= t0).astype(np.float64)
    k = 8.5
    phase = 2.0 * np.pi * (f_lo * dt + (f_hi - f_lo) / k * (1.0 - np.exp(-dt * k)))
    body = np.sin(phase) * np.exp(-dt / decay)
    transient = np.sin(2.0 * np.pi * 360.0 * dt) * np.exp(-dt / 0.025) * 0.12
    return (body + transient) * mask * amp


def brass_pad_note(t: np.ndarray, t0: float, freq: float, attack: float, decay: float, amp: float = 0.09) -> np.ndarray:
    dt = t - t0
    mask = (dt >= 0.0).astype(np.float64)
    dtc = np.maximum(0.0, dt)
    env = smoothstep(dtc / max(1e-4, attack)) * np.exp(-dtc / decay)
    sig = (
        0.64 * np.sin(2.0 * np.pi * freq * dtc)
        + 0.24 * np.sin(2.0 * np.pi * freq * 2.0 * dtc) * np.exp(-dtc / (decay * 0.72))
        + 0.12 * np.sin(2.0 * np.pi * freq * 3.0 * dtc) * np.exp(-dtc / (decay * 0.48))
    )
    return sig * env * mask * amp


def pulse_bass(t: np.ndarray, t0: float, freq: float, dur: float = 0.42, amp: float = 0.16) -> np.ndarray:
    dt = t - t0
    mask = ((dt >= 0.0) & (dt < dur + 0.15)).astype(np.float64)
    dtc = np.maximum(0.0, dt)
    env = smoothstep(dtc / 0.015) * np.exp(-dtc / (dur * 0.48))
    sig = 0.72 * np.sin(2.0 * np.pi * freq * dtc) + 0.28 * np.tanh(1.6 * np.sin(2.0 * np.pi * freq * dtc))
    return sig * env * mask * amp


def main() -> None:
    rng = np.random.default_rng(32030)
    n = int(SAMPLE_RATE * DURATION)
    t = np.linspace(0.0, DURATION, n, endpoint=False)

    # ---- Global evolving graphite sub-drone (D1 / A1 / D2) ----
    drone_env = smoothstep(t / 1.4) * (1.0 - smoothstep((t - 28.4) / 1.6))
    lfo = 0.5 + 0.5 * np.sin(2.0 * np.pi * 0.11 * t - 0.3)
    left = (
        0.22 * np.sin(2.0 * np.pi * 36.71 * t)
        + 0.13 * np.sin(2.0 * np.pi * 55.00 * t)
        + 0.08 * (0.4 + 0.6 * lfo) * np.sin(2.0 * np.pi * 73.42 * t)
    ) * drone_env
    right = (
        0.22 * np.sin(2.0 * np.pi * 36.71 * t + 0.15)
        + 0.13 * np.sin(2.0 * np.pi * 55.12 * t)
        + 0.08 * (0.4 + 0.6 * lfo) * np.sin(2.0 * np.pi * 73.28 * t + 0.35)
    ) * drone_env

    # ---- Filtered airy texture + subtle cinematic risers ----
    kernel = np.ones(44, dtype=np.float64) / 44.0
    air_l = np.convolve(rng.standard_normal(n), kernel, mode="same")
    air_r = np.convolve(rng.standard_normal(n), kernel, mode="same")
    riser_1 = 0.10 * smoothstep((t - 2.4) / 1.6) * (1.0 - smoothstep((t - 4.0) / 0.14))
    riser_2 = 0.08 * smoothstep((t - 7.8) / 1.2) * (1.0 - smoothstep((t - 9.0) / 0.12))
    riser_3 = 0.10 * smoothstep((t - 24.4) / 1.6) * (1.0 - smoothstep((t - 26.0) / 0.14))
    amb_air = 0.045 * env_fade(t, 0.0, 2.5, 6.0) + 0.032 * env_fade(t, 21.0, 24.5, 28.0)
    left += air_l * (amb_air + riser_1 + riser_2 + riser_3)
    right += air_r * (amb_air + riser_1 + riser_2 + riser_3)

    # ---- SCENE 1 (0-4s): Subtle impact + crystalline brass shimmer ----
    op_hit = soft_hit(t, 0.08, f_hi=118.0, f_lo=35.0, decay=1.15, amp=0.38)
    left += op_hit
    right += op_hit
    for f, a, p in [(146.83, 0.075, -0.25), (220.00, 0.06, 0.25), (293.66, 0.042, 0.0), (440.00, 0.025, 0.35)]:
        s = brass_pad_note(t, 0.25, f, attack=1.1, decay=3.2, amp=a)
        left += s * (0.62 - 0.35 * p)
        right += s * (0.62 + 0.35 * p)

    # ---- SCENE 2 (4-9s): Real Engine Reveal + warm gentle pulse (120 BPM) ----
    h4 = soft_hit(t, 4.0, f_hi=140.0, f_lo=38.0, decay=0.80, amp=0.38)
    left += h4
    right += h4
    for f, a, p in [(146.83, 0.08, -0.2), (220.00, 0.065, 0.2), (329.63, 0.035, 0.0)]:
        s = brass_pad_note(t, 4.0, f, attack=0.18, decay=4.2, amp=a)
        left += s * (0.6 - 0.3 * p)
        right += s * (0.6 + 0.3 * p)

    # Controlled 120 BPM rhythmic bass pulse across Scene 2 & 3 (4.0s -> 16.0s)
    beat_notes = [73.42, 73.42, 87.31, 73.42, 65.41, 65.41, 82.41, 73.42]
    beat_idx = 0
    bt = 4.5
    while bt < 16.0:
        intensity = 0.11 if bt < 9.0 else 0.155
        nf = beat_notes[beat_idx % len(beat_notes)]
        pb = pulse_bass(t, bt, nf, dur=0.40, amp=intensity)
        left += pb
        right += pb
        # Soft precision tick off-beat during Scene 3 viewport interactions
        if bt >= 9.0:
            tk = brass_pad_note(t, bt + 0.25, 1174.66 if beat_idx % 2 == 0 else 880.0, attack=0.004, decay=0.065, amp=0.022)
            left += tk * (0.8 if beat_idx % 2 == 0 else 0.4)
            right += tk * (0.4 if beat_idx % 2 == 0 else 0.8)
        bt += 0.5
        beat_idx += 1

    # ---- SCENE 3 (9-16s): Viewport Interaction Accent Tones ----
    h9 = soft_hit(t, 9.0, f_hi=125.0, f_lo=40.0, decay=0.55, amp=0.30)
    left += h9
    right += h9
    for ts, tf in [(11.5, 587.33), (13.0, 659.25), (14.5, 739.99)]:
        ac = brass_pad_note(t, ts, tf, attack=0.015, decay=0.48, amp=0.055)
        left += ac * 0.72
        right += ac * 0.72

    # Subtle ambient harmonic bed in Scene 3
    arp = [293.66, 369.99, 440.00, 587.33]
    for i in range(14):
        ta = 9.2 + i * 0.48
        if ta < 15.8:
            p = -0.35 if i % 2 == 0 else 0.35
            sn = brass_pad_note(t, ta, arp[i % 4], attack=0.02, decay=0.42, amp=0.036)
            left += sn * (0.6 - 0.35 * p)
            right += sn * (0.6 + 0.35 * p)

    # ---- SCENE 4 (16-22s): 5 Technology Highlight Hits (1.2s spacing) ----
    tech_freqs = [293.66, 329.63, 369.99, 440.00, 493.88]
    for i, tf in enumerate(tech_freqs):
        tt = 16.0 + i * 1.2
        ht = soft_hit(t, tt, f_hi=142.0, f_lo=42.0, decay=0.42, amp=0.31)
        ch = brass_pad_note(t, tt, tf, attack=0.02, decay=0.95, amp=0.068)
        ch5 = brass_pad_note(t, tt, tf * 1.5, attack=0.04, decay=0.75, amp=0.028)
        left += ht + ch * (0.82 if i % 2 == 0 else 0.62) + ch5 * 0.5
        right += ht + ch * (0.62 if i % 2 == 0 else 0.82) + ch5 * 0.7

    # ---- SCENE 5 (22-26s): Product Identity Rising Warm Swell ----
    h22 = soft_hit(t, 22.0, f_hi=112.0, f_lo=38.0, decay=0.95, amp=0.30)
    left += h22
    right += h22
    for f, a, p in [(146.83, 0.09, -0.25), (220.00, 0.075, 0.25), (293.66, 0.055, -0.15), (369.99, 0.048, 0.2)]:
        sw = brass_pad_note(t, 22.0, f, attack=1.4, decay=3.6, amp=a)
        left += sw * (0.62 - 0.3 * p)
        right += sw * (0.62 + 0.3 * p)

    # ---- SCENE 6 (26-30s): Final Brand Reveal Chord Resolution ----
    h26 = soft_hit(t, 26.0, f_hi=150.0, f_lo=34.0, decay=1.45, amp=0.44)
    left += h26
    right += h26
    final_chord = [
        (73.42, 0.145, 0.0),
        (110.00, 0.115, -0.25),
        (146.83, 0.105, 0.25),
        (185.00, 0.08, -0.35),   # Warm F#3
        (220.00, 0.09, 0.35),
        (293.66, 0.068, 0.0),
        (440.00, 0.036, 0.25),
    ]
    for f, a, p in final_chord:
        fc = brass_pad_note(t, 26.0, f, attack=0.05, decay=2.45, amp=a)
        left += fc * (0.62 - 0.35 * p)
        right += fc * (0.62 + 0.35 * p)

    # Clean master fade in/out (no abrupt cutoff)
    mf = smoothstep(t / 0.12) * (1.0 - smoothstep((t - 29.15) / 0.85))
    left *= mf
    right *= mf

    # Gentle soft limiter + normalize to -1.5 dBFS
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

    print(f"Generated 30s soundtrack: {OUT_PATH} ({OUT_PATH.stat().st_size:,} bytes, {DURATION:.2f}s @ {SAMPLE_RATE} Hz stereo)")


if __name__ == "__main__":
    main()
