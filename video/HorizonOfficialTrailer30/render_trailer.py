"""Composites the official 30-second Horizon Engine v0.32.0 Product Trailer
from 100% genuine recorded Horizon Engine footage + restrained intro/outro
motion graphics and clean typography overlays.

Specs:
  - 1920x1080 @ 30 FPS (exact 900 frames = 30.00s)
  - H.264 High (yuv420p, CRF 16, YouTube-ready bitrate) + AAC 48 kHz stereo 192 kbps
  - Official palette: Graphite #16171A, Charcoal #1F2126, Antique Brass #C59B4E, Warm Silver #C8C4BC
  - ALL editor footage comes directly from recordings/raw_showcase.mp4 (captured
    live from dist/HorizonEngine-v0.32.0/Horizon.exe via FFmpeg gdigrab).

Run:
    py video/HorizonOfficialTrailer30/render_trailer.py
"""

from __future__ import annotations

import math
import subprocess
import time
from pathlib import Path
from typing import Tuple

import imageio_ffmpeg
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent
ASSETS = ROOT / "assets"
RECORDINGS = ROOT / "recordings"
PREVIEWS = ROOT / "previews"

RAW_MP4 = RECORDINGS / "raw_showcase.mp4"
LOGO_PATH = ASSETS / "horizon_logo.png"
AUDIO_PATH = ASSETS / "horizon_trailer_30s.wav"
OUT_MP4 = ROOT / "HorizonOfficialTrailer30.mp4"

W, H = 1920, 1080
FPS = 30
DURATION = 30.0
TOTAL_FRAMES = int(FPS * DURATION)  # 900 exact frames

# Official Horizon Studio palette
GRAPHITE_DEEP = (13, 14, 17)
GRAPHITE = (22, 23, 26)       # #16171A
CHARCOAL = (31, 33, 38)       # #1F2126
BRASS = (197, 155, 78)        # #C59B4E
BRASS_BRIGHT = (226, 190, 115)
SILVER = (200, 196, 188)      # #C8C4BC
SILVER_BRIGHT = (240, 237, 230)
SILVER_MUTED = (145, 141, 134)

FONT_DIR = Path(r"C:\Windows\Fonts")


def load_font(name: str, size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONT_DIR / name), size)


FONTS = {
    "title": load_font("segoeuib.ttf", 86),
    "title_sm": load_font("segoeuib.ttf", 64),
    "sub_light": load_font("segoeuil.ttf", 38),
    "overlay_h": load_font("segoeuib.ttf", 44),
    "overlay_s": load_font("consolab.ttf", 21),
    "tech_big": load_font("segoeuib.ttf", 84),
    "tech_sub": load_font("consola.ttf", 24),
    "ver": load_font("segoeuib.ttf", 27),
    "org": load_font("segoeui.ttf", 24),
    "url": load_font("consola.ttf", 25),
    "tag_final": load_font("segoeuil.ttf", 30),
    "badge": load_font("consolab.ttf", 16),
}


def clamp(v: float, lo: float = 0.0, hi: float = 1.0) -> float:
    return max(lo, min(hi, v))


def smoothstep(e0: float, e1: float, x: float) -> float:
    t = clamp((x - e0) / max(1e-6, e1 - e0))
    return t * t * (3.0 - 2.0 * t)


def ease_out_cubic(x: float) -> float:
    x = clamp(x)
    return 1.0 - (1.0 - x) ** 3


def ease_in_out(x: float) -> float:
    x = clamp(x)
    return 4 * x * x * x if x < 0.5 else 1 - ((-2 * x + 2) ** 3) / 2


def draw_tracked_text(
    draw: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    text: str,
    font: ImageFont.FreeTypeFont,
    fill: Tuple[int, int, int, int],
    tracking: float = 0.0,
) -> float:
    widths = [draw.textlength(ch, font=font) for ch in text]
    total_w = sum(widths) + tracking * max(0, len(text) - 1)
    bbox = font.getbbox("Hg")
    th = bbox[3] - bbox[1]
    x = cx - total_w / 2.0
    y = cy - th / 2.0 - bbox[1]
    for ch, cw in zip(text, widths):
        draw.text((x, y), ch, font=font, fill=fill)
        x += cw + tracking
    return total_w


def build_graphite_bg() -> np.ndarray:
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    nx = (xx - W * 0.5) / (W * 0.52)
    ny = (yy - H * 0.48) / (H * 0.56)
    r2 = nx * nx + ny * ny
    vig = np.clip(1.0 - 0.56 * r2, 0.22, 1.0)[..., None]
    base = np.array(GRAPHITE_DEEP, dtype=np.float32) + (np.array(CHARCOAL, dtype=np.float32) - np.array(GRAPHITE_DEEP, dtype=np.float32)) * vig
    glow = np.exp(-(nx * nx * 1.55 + (ny + 0.03) ** 2 * 3.6))[..., None]
    base += np.array([22.0, 16.0, 7.0], dtype=np.float32) * glow
    return np.clip(base, 0, 255).astype(np.uint8)


def make_particles(count: int = 90) -> list[dict]:
    rng = np.random.default_rng(202630)
    pts = []
    for _ in range(count):
        depth = float(rng.uniform(0.28, 1.0))
        pts.append({
            "x": float(rng.uniform(0.0, W)),
            "y": float(rng.uniform(0.0, H)),
            "vx": float(rng.uniform(-14.0, 14.0)) * depth,
            "vy": float(rng.uniform(-24.0, -6.0)) * depth,
            "r": float(rng.uniform(1.2, 4.2)) * depth,
            "phase": float(rng.uniform(0.0, math.tau)),
            "speed": float(rng.uniform(1.1, 2.8)),
            "alpha": float(rng.uniform(0.24, 0.85)) * depth,
            "bright": bool(rng.random() > 0.62),
        })
    return pts


def draw_particles(layer: Image.Image, pts: list[dict], t: float, alpha: float) -> None:
    if alpha <= 0.01:
        return
    d = ImageDraw.Draw(layer, "RGBA")
    for p in pts:
        x = (p["x"] + p["vx"] * t) % W
        y = (p["y"] + p["vy"] * t) % H
        tw = 0.55 + 0.45 * math.sin(t * p["speed"] + p["phase"])
        a = int(255 * clamp(p["alpha"] * tw * alpha))
        if a < 3:
            continue
        col = BRASS_BRIGHT if p["bright"] else BRASS
        r = p["r"]
        if r >= 2.5:
            d.ellipse((x - r * 2.2, y - r * 2.2, x + r * 2.2, y + r * 2.2), fill=(*col, a // 5))
        d.ellipse((x - r, y - r, x + r, y + r), fill=(*col, a))


def load_raw_frames(ffmpeg: str, path: Path) -> Tuple[np.ndarray, float]:
    """Decode recordings/raw_showcase.mp4 once into uint8 RGB frames (1280x720)
    for deterministic frame-exact scrubbing with zero seek jitter."""
    rw, rh = 1280, 720
    cmd = [
        ffmpeg, "-v", "error",
        "-i", str(path),
        "-vf", "fps=30",
        "-f", "rawvideo",
        "-pix_fmt", "rgb24",
        "-",
    ]
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert proc.stdout is not None
    raw = proc.stdout.read()
    err = proc.stderr.read().decode("utf-8", "replace") if proc.stderr else ""
    rc = proc.wait()
    if rc != 0:
        raise RuntimeError(f"Failed decoding {path}: {err}")
    frame_bytes = rw * rh * 3
    count = len(raw) // frame_bytes
    arr = np.frombuffer(raw[: count * frame_bytes], dtype=np.uint8).reshape((count, rh, rw, 3))
    print(f"Loaded {count} genuine Horizon Engine frames ({count / 30.0:.2f}s @ 1280x720)", flush=True)
    return arr, count / 30.0


def crop_zoom_frame(frame_rgb: np.ndarray, zoom: float = 1.0, focus_x: float = 0.5, focus_y: float = 0.5) -> Image.Image:
    """Cleanly crops and Lanczos-upscales real 1280x720 footage to 1920x1080."""
    src_h, src_w = frame_rgb.shape[:2]
    zoom = max(1.0, zoom)
    cw = src_w / zoom
    ch = src_h / zoom
    cx = clamp(focus_x * src_w, cw * 0.5, src_w - cw * 0.5)
    cy = clamp(focus_y * src_h, ch * 0.5, src_h - ch * 0.5)
    box = (cx - cw * 0.5, cy - ch * 0.5, cx + cw * 0.5, cy + ch * 0.5)
    im = Image.fromarray(frame_rgb, mode="RGB")
    return im.crop((int(round(box[0])), int(round(box[1])), int(round(box[2])), int(round(box[3])))).resize((W, H), Image.Resampling.LANCZOS)


def sample_raw(raw: np.ndarray, raw_sec: float) -> np.ndarray:
    idx = int(round(clamp(raw_sec, 0.0, (len(raw) - 1) / 30.0) * 30.0))
    idx = max(0, min(len(raw) - 1, idx))
    return raw[idx]


def apply_cinema_vignette(img_rgba: Image.Image, strength: float = 0.24) -> Image.Image:
    """Very light edge vignette keeping real UI readable and authentic."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    nx = (xx - W * 0.5) / (W * 0.54)
    ny = (yy - H * 0.5) / (H * 0.56)
    mask = np.clip(1.0 - strength * (nx * nx + ny * ny) ** 1.35, 1.0 - strength * 1.15, 1.0)
    arr = np.asarray(img_rgba, dtype=np.float32)
    arr[..., :3] *= mask[..., None]
    return Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8), mode="RGBA")


def draw_lower_third(
    overlay: Image.Image,
    headline: str,
    subtitle: str,
    alpha: float,
    x: int = 72,
    y: int = H - 156,
) -> None:
    if alpha <= 0.01:
        return
    d = ImageDraw.Draw(overlay, "RGBA")
    hw = max(d.textlength(headline, font=FONTS["overlay_h"]), d.textlength(subtitle, font=FONTS["overlay_s"]))
    pad_x, pad_y = 26, 18
    box = (x, y, int(x + hw + pad_x * 2 + 12), y + 104)
    d.rectangle(box, fill=(*GRAPHITE_DEEP, int(206 * alpha)), outline=(*CHARCOAL, int(235 * alpha)), width=1)
    # Left antique brass accent bar
    d.rectangle((x, y, x + 5, y + 104), fill=(*BRASS, int(250 * alpha)))
    d.text((x + pad_x + 4, y + pad_y - 4), headline, font=FONTS["overlay_h"], fill=(*SILVER_BRIGHT, int(255 * alpha)))
    d.text((x + pad_x + 4, y + pad_y + 52), subtitle, font=FONTS["overlay_s"], fill=(*BRASS_BRIGHT, int(240 * alpha)))


def draw_top_badge(overlay: Image.Image, text: str, alpha: float) -> None:
    if alpha <= 0.01:
        return
    d = ImageDraw.Draw(overlay, "RGBA")
    tw = d.textlength(text, font=FONTS["badge"])
    x1 = W - 44
    x0 = int(x1 - tw - 28)
    y0, y1 = 28, 60
    d.rectangle((x0, y0, x1, y1), fill=(*GRAPHITE_DEEP, int(195 * alpha)), outline=(*BRASS, int(145 * alpha)), width=1)
    d.text((x0 + 14, y0 + 7), text, font=FONTS["badge"], fill=(*BRASS_BRIGHT, int(235 * alpha)))


def render_intro(t: float, bg: np.ndarray, logo_rgba: Image.Image, particles: list[dict]) -> Image.Image:
    img = Image.fromarray(bg.copy(), mode="RGB").convert("RGBA")
    p_a = smoothstep(0.0, 1.2, t) * (1.0 - 0.35 * smoothstep(3.3, 4.0, t))
    pl = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw_particles(pl, particles, t, p_a)
    img = Image.alpha_composite(img, pl)

    a = smoothstep(0.22, 1.15, t) * (1.0 - smoothstep(3.45, 4.0, t))
    # Subtle brass diagonal light sweep
    sweep_x = -460.0 + (W + 960.0) * ease_in_out((t - 0.45) / 2.4)
    band = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    bd = ImageDraw.Draw(band, "RGBA")
    bd.polygon(
        [(sweep_x - 240, 0), (sweep_x + 110, 0), (sweep_x - 160, H), (sweep_x - 510, H)],
        fill=(*BRASS_BRIGHT, int(24 * a)),
    )
    band = band.filter(ImageFilter.GaussianBlur(radius=48))
    img = Image.alpha_composite(img, band)

    ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(ov, "RGBA")

    lsz = 158
    ly = int(H * 0.5 - 122 + (1.0 - ease_out_cubic((t - 0.12) / 1.05)) * 26)
    lg = logo_rgba.resize((lsz, lsz), Image.Resampling.LANCZOS)
    lg.putalpha(lg.split()[3].point(lambda px: int(px * a)))
    ov.alpha_composite(lg, (W // 2 - lsz // 2, ly - lsz // 2))

    drift = (1.0 - ease_out_cubic((t - 0.35) / 1.15)) * 20.0
    trk = 16.0 + (1.0 - ease_out_cubic((t - 0.35) / 1.6)) * 11.0
    draw_tracked_text(d, W * 0.5, H * 0.5 + 18 + drift, "HORIZON ENGINE", FONTS["title"], (*SILVER_BRIGHT, int(255 * a)), tracking=trk)

    line_w = 430.0 * ease_out_cubic((t - 0.35) / 1.1)
    d.line((W * 0.5 - line_w, H * 0.5 + 80, W * 0.5 + line_w, H * 0.5 + 80), fill=(*BRASS, int(210 * a)), width=2)

    sub_a = smoothstep(0.95, 1.85, t) * (1.0 - smoothstep(3.45, 4.0, t))
    draw_tracked_text(d, W * 0.5, H * 0.5 + 124 + drift * 0.4, "A lightweight 3D game engine.", FONTS["sub_light"], (*SILVER, int(245 * sub_a)), tracking=2.0)

    return Image.alpha_composite(img, ov)


def render_outro(t: float, bg: np.ndarray, logo_rgba: Image.Image, particles: list[dict]) -> Image.Image:
    lt = t - 26.0
    img = Image.fromarray(bg.copy(), mode="RGB").convert("RGBA")
    p_a = 0.65 * smoothstep(0.0, 0.7, lt) * (1.0 - smoothstep(3.35, 4.0, lt))
    pl = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw_particles(pl, particles, t, p_a)
    img = Image.alpha_composite(img, pl)

    a = smoothstep(0.05, 0.75, lt) * (1.0 - smoothstep(3.35, 4.0, lt))
    ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(ov, "RGBA")

    # Pulse ring
    ru = clamp(lt / 2.2)
    rr = 95.0 + ru * 175.0
    ra = int(120 * (1.0 - ru) * a)
    if ra > 2:
        d.ellipse((W * 0.5 - rr, H * 0.5 - 165 - rr, W * 0.5 + rr, H * 0.5 - 165 + rr), outline=(*BRASS, ra), width=2)

    lsz = 160
    ly = int(H * 0.5 - 165)
    lg = logo_rgba.resize((lsz, lsz), Image.Resampling.LANCZOS)
    lg.putalpha(lg.split()[3].point(lambda px: int(px * a)))
    ov.alpha_composite(lg, (W // 2 - lsz // 2, ly - lsz // 2))

    draw_tracked_text(d, W * 0.5, H * 0.5 - 24, "HORIZON ENGINE", FONTS["title"], (*SILVER_BRIGHT, int(255 * a)), tracking=14.0)
    bw = 320.0 * ease_out_cubic(lt / 0.85)
    d.line((W * 0.5 - bw, H * 0.5 + 36, W * 0.5 + bw, H * 0.5 + 36), fill=(*BRASS, int(215 * a)), width=2)
    draw_tracked_text(d, W * 0.5, H * 0.5 + 78, "VERSION 0.32.0  ·  HORIZON INTERACTIVE", FONTS["ver"], (*BRASS_BRIGHT, int(248 * a)), tracking=5.5)
    draw_tracked_text(d, W * 0.5, H * 0.5 + 128, "https://horizon-development.pages.dev/", FONTS["url"], (*SILVER, int(230 * a)), tracking=1.0)
    sub_a = smoothstep(0.6, 1.3, lt) * (1.0 - smoothstep(3.35, 4.0, lt))
    draw_tracked_text(d, W * 0.5, H * 0.5 + 190, "BEYOND IMAGINATION.", FONTS["tag_final"], (*SILVER_BRIGHT, int(228 * sub_a)), tracking=9.5)

    return Image.alpha_composite(img, ov)


def main() -> None:
    for p in (RAW_MP4, LOGO_PATH, AUDIO_PATH):
        if not p.exists():
            raise FileNotFoundError(f"Required input missing: {p}")

    PREVIEWS.mkdir(parents=True, exist_ok=True)
    ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
    raw_frames, raw_dur = load_raw_frames(ffmpeg, RAW_MP4)
    if raw_dur < 41.0:
        raise RuntimeError(f"Unexpected short raw recording: {raw_dur:.2f}s")

    bg = build_graphite_bg()
    logo_rgba = Image.open(LOGO_PATH).convert("RGBA")
    particles = make_particles(90)
    grain_rng = np.random.default_rng(320)

    # Precompute light vignette mask for real footage
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    nx = (xx - W * 0.5) / (W * 0.54)
    ny = (yy - H * 0.5) / (H * 0.56)
    vig_mask = np.clip(1.0 - 0.16 * (nx * nx + ny * ny) ** 1.35, 0.80, 1.0)[..., None]

    # Scene 3 exact real interaction clips (out_start, out_end, raw_start, raw_end, zoom, fx, fy, label, sub)
    s3_clips = [
        (9.0, 10.6, 6.7, 9.6, 1.07, 0.49, 0.42, "INTUITIVE VIEWPORT CONTROLS", "ORBIT  ·  RIGHT MOUSE BUTTON + DRAG"),
        (10.6, 11.7, 10.2, 12.4, 1.08, 0.49, 0.42, "INTUITIVE VIEWPORT CONTROLS", "PAN  ·  MIDDLE MOUSE BUTTON + DRAG"),
        (11.7, 12.7, 12.6, 14.5, 1.10, 0.49, 0.42, "INTUITIVE VIEWPORT CONTROLS", "ZOOM  ·  MOUSE WHEEL"),
        (12.7, 13.8, 17.5, 20.1, 1.14, 0.52, 0.42, "MOVE. ROTATE. SCALE.", "MOVE GIZMO  ·  REAL AXIS DRAG"),
        (13.8, 14.9, 20.8, 23.8, 1.15, 0.52, 0.42, "MOVE. ROTATE. SCALE.", "ROTATE GIZMO  ·  48-SEGMENT 3D RINGS"),
        (14.9, 16.0, 24.4, 27.3, 1.15, 0.52, 0.42, "MOVE. ROTATE. SCALE.", "SCALE GIZMO  ·  UNIFORM CENTER HANDLE"),
    ]

    # Scene 4 verified technology cuts over matching REAL engine tabs
    s4_cuts = [
        (16.0, 17.2, 27.9, 29.1, "C++20 CORE", "NATIVE ENGINE  ·  120 FPS PROFILER"),
        (17.2, 18.4, 33.1, 34.3, "OPENGL 3.3", "PBR MATERIALS  ·  DIRECTIONAL SHADOWS"),
        (18.4, 19.6, 30.5, 31.7, "C# SCRIPTING", ".NET 8+ CORECLR  ·  HOT-RELOADABLE"),
        (19.6, 20.8, 29.0, 30.2, "PHYSICS SYSTEM", "SPATIAL-HASH BROADPHASE  ·  RAYCASTS"),
        (20.8, 22.0, 4.9, 6.1, "SCENE MANAGEMENT", "HIERARCHY  ·  INSPECTOR  ·  UNDO/REDO"),
    ]

    def get_scene_frame(t: float) -> Image.Image:
        # SCENE 1: 0.0 - 4.0s (Opening Graphics)
        if t < 4.0:
            return render_intro(t, bg, logo_rgba, particles)

        # SCENE 2: 4.0 - 9.0s (Real Engine Reveal + Live Ray Selection)
        if t < 9.0:
            u = (t - 4.0) / 5.0
            raw_t = 0.8 + u * 5.2  # 0.8s -> 6.0s (establishing + left-click ray pick!)
            zoom = 1.0 + 0.055 * ease_in_out(u)
            fr = crop_zoom_frame(sample_raw(raw_frames, raw_t), zoom=zoom, focus_x=0.50, focus_y=0.45).convert("RGBA")
            ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
            la = smoothstep(4.25, 4.85, t) * (1.0 - smoothstep(8.45, 8.95, t))
            draw_lower_third(ov, "CREATE WITHOUT LIMITS.", "REAL-TIME CAPTURE  ·  HORIZON ENGINE v0.32.0", la)
            draw_top_badge(ov, "ACTUAL ENGINE CAPTURE  ·  HORIZON v0.32.0", la)
            return Image.alpha_composite(fr, ov)

        # SCENE 3: 9.0 - 16.0s (Real Viewport Interactions)
        if t < 16.0:
            for c0, c1, r0, r1, z, fx, fy, head, sub in s3_clips:
                if c0 <= t < c1:
                    u = (t - c0) / (c1 - c0)
                    raw_t = r0 + u * (r1 - r0)
                    fr = crop_zoom_frame(sample_raw(raw_frames, raw_t), zoom=z + 0.015 * u, focus_x=fx, focus_y=fy).convert("RGBA")
                    ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
                    a_sub = smoothstep(0.0, 0.14, u) * (1.0 - smoothstep(0.86, 1.0, u))
                    draw_lower_third(ov, head, sub, a_sub, x=60, y=H - 144)
                    draw_top_badge(ov, "LIVE VIEWPORT RECORDING  ·  v0.32.0", 0.92)
                    return Image.alpha_composite(fr, ov)

        # SCENE 4: 16.0 - 22.0s (Engine Technology over Real Tabs)
        if t < 22.0:
            for c0, c1, r0, r1, title, sub in s4_cuts:
                if c0 <= t < c1:
                    u = (t - c0) / (c1 - c0)
                    raw_t = r0 + u * (r1 - r0)
                    fr = crop_zoom_frame(sample_raw(raw_frames, raw_t), zoom=1.03 + 0.03 * u, focus_x=0.5, focus_y=0.60).convert("RGBA")
                    # Dark translucent charcoal scrim so real UI stays recognizable behind crisp typography
                    scrim = Image.new("RGBA", (W, H), (*GRAPHITE_DEEP, 168))
                    fr = Image.alpha_composite(fr, scrim)
                    ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
                    d = ImageDraw.Draw(ov, "RGBA")
                    ta = smoothstep(0.0, 0.18, u) * (1.0 - smoothstep(0.80, 1.0, u))
                    dy = (1.0 - ease_out_cubic(min(1.0, u * 2.5))) * 18.0
                    bw = 260.0 * ease_out_cubic(min(1.0, u * 2.2))
                    d.line((W * 0.5 - bw, H * 0.5 + 26, W * 0.5 + bw, H * 0.5 + 26), fill=(*BRASS, int(235 * ta)), width=2)
                    draw_tracked_text(d, W * 0.5, H * 0.5 - 32 + dy, title, FONTS["tech_big"], (*SILVER_BRIGHT, int(255 * ta)), tracking=7.5)
                    draw_tracked_text(d, W * 0.5, H * 0.5 + 66 + dy * 0.4, sub, FONTS["tech_sub"], (*BRASS_BRIGHT, int(240 * ta)), tracking=4.0)
                    draw_top_badge(ov, "VERIFIED IN HORIZON ENGINE v0.32.0", ta * 0.85)
                    return Image.alpha_composite(fr, ov)

        # SCENE 5: 22.0 - 26.0s (Product Identity — Clean Real Hero Shot)
        if t < 26.0:
            u = (t - 22.0) / 4.0
            raw_t = 36.2 + u * 5.4
            fr = crop_zoom_frame(sample_raw(raw_frames, raw_t), zoom=1.00 + 0.065 * ease_in_out(u), focus_x=0.49, focus_y=0.44).convert("RGBA")
            ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
            if u < 0.5:
                a5 = smoothstep(0.0, 0.18, u) * (1.0 - smoothstep(0.42, 0.50, u))
                draw_lower_third(ov, "BUILT FOR CREATORS.", "LIGHTWEIGHT  ·  TRANSPARENT  ·  OPEN SOURCE (MIT)", a5)
            else:
                a5 = smoothstep(0.50, 0.62, u) * (1.0 - smoothstep(0.88, 1.0, u))
                draw_lower_third(ov, "DESIGNED FOR ACCESSIBILITY.", "WINDOWS x64  ·  INTEGRATED GPU FRIENDLY", a5)
            draw_top_badge(ov, "HORIZON STUDIO v0.32.0", 0.90)
            return Image.alpha_composite(fr, ov)

        # SCENE 6: 26.0 - 30.0s (Final Brand Reveal)
        return render_outro(t, bg, logo_rgba, particles)

    cmd = [
        ffmpeg, "-y",
        "-f", "rawvideo",
        "-vcodec", "rawvideo",
        "-pix_fmt", "rgb24",
        "-s", f"{W}x{H}",
        "-r", str(FPS),
        "-i", "-",
        "-i", str(AUDIO_PATH),
        "-c:v", "libx264",
        "-preset", "medium",
        "-crf", "16",
        "-maxrate", "14M",
        "-bufsize", "28M",
        "-pix_fmt", "yuv420p",
        "-movflags", "+faststart",
        "-c:a", "aac",
        "-b:a", "192k",
        "-ar", "48000",
        "-shortest",
        str(OUT_MP4),
    ]

    preview_map = {
        60: "01_intro_2.0s.png",
        195: "02_reveal_6.5s.png",
        295: "03a_orbit_9.8s.png",
        430: "03b_rotate_14.3s.png",
        460: "03c_scale_15.3s.png",
        570: "04_tech_19.0s.png",
        705: "05_identity_23.5s.png",
        835: "06_outro_27.8s.png",
    }

    t0 = time.perf_counter()
    proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stderr=subprocess.PIPE)
    assert proc.stdin is not None
    try:
        for i in range(TOTAL_FRAMES):
            t = i / FPS
            frame_im = get_scene_frame(t)

            # Subtle cross-dissolves at major scene transitions (0.28s)
            for bound in (4.0, 9.0, 16.0, 22.0, 26.0):
                dist = abs(t - bound)
                if dist < 0.14:
                    fade_t = smoothstep(0.0, 0.14, dist)
                    arr_f = np.asarray(frame_im.convert("RGB"), dtype=np.float32) * (0.28 + 0.72 * fade_t)
                    frame_im = Image.fromarray(np.clip(arr_f, 0, 255).astype(np.uint8), mode="RGB").convert("RGBA")

            rgb = np.asarray(frame_im.convert("RGB"), dtype=np.float32)
            # Restrained vignette on live footage scenes only
            if 4.0 <= t < 26.0:
                rgb *= vig_mask
            # Subtle film grain (±1.5 levels) to eliminate gradient banding in H.264
            if t < 4.0 or t >= 26.0 or (16.0 <= t < 22.0):
                rgb += grain_rng.integers(-2, 3, size=(H, W, 1), dtype=np.int16).astype(np.float32)

            out_u8 = np.clip(rgb, 0, 255).astype(np.uint8)
            proc.stdin.write(out_u8.tobytes())
            if i in preview_map:
                Image.fromarray(out_u8).save(PREVIEWS / preview_map[i])
            if (i + 1) % 150 == 0 or i == TOTAL_FRAMES - 1:
                print(f"  Rendered {i + 1}/{TOTAL_FRAMES} frames ({(i + 1) / FPS:.1f}s) in {time.perf_counter() - t0:.1f}s", flush=True)
    finally:
        proc.stdin.close()

    stderr = proc.stderr.read().decode("utf-8", "replace") if proc.stderr else ""
    rc = proc.wait()
    if rc != 0:
        print(stderr[-1000:])
        raise RuntimeError(f"FFmpeg encode failed rc={rc}")

    sz = OUT_MP4.stat().st_size
    print(f"SUCCESS: {OUT_MP4} ({sz:,} bytes, {sz / (1024 * 1024):.2f} MB)")


if __name__ == "__main__":
    main()
