"""Renders the 15-second cinematic promotional video for Horizon Engine v0.32.0.

Specs:
  - 1920x1080 @ 30 FPS (450 frames, 15.0 seconds)
  - H.264 (yuv420p, CRF 18) + AAC stereo 192 kbps
  - Official palette: Graphite #16171A, Charcoal #1F2126, Antique Brass #C59B4E, Warm Silver #C8C4BC
  - Uses actual repository logo asset: assets/horizon_logo.png
  - 6-10s segment is an original 3D-inspired viewport visualization (NOT a fabricated screenshot).

Run from repo root or this directory:
    py video/HorizonTrailerTest/generate_audio.py
    py video/HorizonTrailerTest/render_trailer.py
"""

from __future__ import annotations

import math
import subprocess
import time
from pathlib import Path
from typing import Iterable, Tuple

import imageio_ffmpeg
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent
ASSETS = ROOT / "assets"
PREVIEWS = ROOT / "previews"
LOGO_PATH = ASSETS / "horizon_logo.png"
AUDIO_PATH = ASSETS / "horizon_soundtrack.wav"
OUT_MP4 = ROOT / "HorizonTrailerTest.mp4"

W, H = 1920, 1080
FPS = 30
DURATION = 15.0
TOTAL_FRAMES = int(FPS * DURATION)

# Official Horizon Studio palette (RGB)
GRAPHITE_DEEP = (13, 14, 17)
GRAPHITE = (22, 23, 26)       # #16171A
CHARCOAL = (31, 33, 38)       # #1F2126
BRASS = (197, 155, 78)        # #C59B4E
BRASS_BRIGHT = (226, 190, 115)
BRASS_DIM = (118, 92, 46)
SILVER = (200, 196, 188)      # #C8C4BC
SILVER_BRIGHT = (238, 235, 228)
SILVER_MUTED = (128, 125, 118)

# Muted gizmo axis colors matching Horizon Editor style (restrained, no neon)
AXIS_X = (202, 86, 76)
AXIS_Y = (104, 172, 112)
AXIS_Z = (98, 140, 182)

FONT_DIR = Path(r"C:\Windows\Fonts")


def load_font(name: str, size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONT_DIR / name), size)


FONTS = {
    "hero_title": load_font("segoeuib.ttf", 88),
    "hero_sub": load_font("segoeuil.ttf", 34),
    "tagline": load_font("segoeuil.ttf", 64),
    "pillar_big": load_font("segoeuib.ttf", 96),
    "pillar_sub": load_font("segoeui.ttf", 30),
    "hud_label": load_font("consolab.ttf", 21),
    "hud_small": load_font("consola.ttf", 18),
    "url": load_font("consola.ttf", 28),
    "ver": load_font("segoeuib.ttf", 28),
}


def clamp(v: float, lo: float = 0.0, hi: float = 1.0) -> float:
    return max(lo, min(hi, v))


def ease_out_cubic(x: float) -> float:
    x = clamp(x)
    return 1.0 - (1.0 - x) ** 3


def ease_in_out_cubic(x: float) -> float:
    x = clamp(x)
    return 4 * x * x * x if x < 0.5 else 1 - ((-2 * x + 2) ** 3) / 2


def smoothstep(edge0: float, edge1: float, x: float) -> float:
    t = clamp((x - edge0) / max(1e-6, edge1 - edge0))
    return t * t * (3.0 - 2.0 * t)


def draw_tracked_text(
    draw: ImageDraw.ImageDraw,
    center_x: float,
    center_y: float,
    text: str,
    font: ImageFont.FreeTypeFont,
    fill: Tuple[int, int, int, int],
    tracking: float = 0.0,
) -> float:
    widths = [draw.textlength(ch, font=font) for ch in text]
    total_w = sum(widths) + tracking * max(0, len(text) - 1)
    bbox = font.getbbox("Hg")
    th = bbox[3] - bbox[1]
    x = center_x - total_w / 2.0
    y = center_y - th / 2.0 - bbox[1]
    for ch, cw in zip(text, widths):
        draw.text((x, y), ch, font=font, fill=fill)
        x += cw + tracking
    return total_w


def build_base_background() -> np.ndarray:
    """Smooth radial graphite vignette with subtle warm-brass center lift."""
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    nx = (xx - W * 0.5) / (W * 0.52)
    ny = (yy - H * 0.48) / (H * 0.56)
    r2 = nx * nx + ny * ny
    vig = np.clip(1.0 - 0.55 * r2, 0.22, 1.0)[..., None]

    c_deep = np.array(GRAPHITE_DEEP, dtype=np.float32)
    c_mid = np.array(CHARCOAL, dtype=np.float32)
    base = c_deep + (c_mid - c_deep) * vig

    # Tiny warm antique-brass atmospheric glow near horizon center
    glow = np.exp(-(nx * nx * 1.6 + (ny + 0.04) ** 2 * 3.8))[..., None]
    base += np.array([22.0, 16.0, 7.0], dtype=np.float32) * glow
    return np.clip(base, 0, 255).astype(np.uint8)


def make_particles(count: int = 95) -> list[dict]:
    rng = np.random.default_rng(2026)
    pts = []
    for _ in range(count):
        depth = float(rng.uniform(0.25, 1.0))
        pts.append({
            "x": float(rng.uniform(0.0, W)),
            "y": float(rng.uniform(0.0, H)),
            "vx": float(rng.uniform(-16.0, 16.0)) * depth,
            "vy": float(rng.uniform(-28.0, -7.0)) * depth,
            "r": float(rng.uniform(1.2, 4.6)) * depth,
            "phase": float(rng.uniform(0.0, math.tau)),
            "speed": float(rng.uniform(1.2, 3.0)),
            "alpha": float(rng.uniform(0.22, 0.85)) * depth,
            "bright": bool(rng.random() > 0.65),
        })
    return pts


def draw_particles(layer: Image.Image, pts: list[dict], t: float, master_alpha: float) -> None:
    if master_alpha <= 0.01:
        return
    d = ImageDraw.Draw(layer, "RGBA")
    for p in pts:
        x = (p["x"] + p["vx"] * t) % W
        y = (p["y"] + p["vy"] * t) % H
        twinkle = 0.55 + 0.45 * math.sin(t * p["speed"] + p["phase"])
        a = int(255 * clamp(p["alpha"] * twinkle * master_alpha))
        if a < 3:
            continue
        col = BRASS_BRIGHT if p["bright"] else BRASS
        r = p["r"]
        if r >= 2.6:
            d.ellipse((x - r * 2.2, y - r * 2.2, x + r * 2.2, y + r * 2.2), fill=(*col, a // 5))
        d.ellipse((x - r, y - r, x + r, y + r), fill=(*col, a))


# --- Minimal 3D math helpers for the 6-10s viewport showcase ---
def rot_x(v: np.ndarray, a: float) -> np.ndarray:
    c, s = math.cos(a), math.sin(a)
    return np.array([v[0], c * v[1] - s * v[2], s * v[1] + c * v[2]], dtype=np.float64)


def rot_y(v: np.ndarray, a: float) -> np.ndarray:
    c, s = math.cos(a), math.sin(a)
    return np.array([c * v[0] + s * v[2], v[1], -s * v[0] + c * v[2]], dtype=np.float64)


def project(p: np.ndarray, yaw: float, pitch: float, dist: float, fov: float = 1120.0) -> Tuple[float, float, float] | None:
    q = rot_y(p, -yaw)
    q = rot_x(q, -pitch)
    z = q[2] + dist
    if z <= 0.15:
        return None
    s = fov / z
    return (W * 0.5 + q[0] * s, H * 0.51 - q[1] * s, z)


def draw_3d_line(
    draw: ImageDraw.ImageDraw,
    a: np.ndarray,
    b: np.ndarray,
    yaw: float,
    pitch: float,
    dist: float,
    color: Tuple[int, int, int, int],
    width: int = 2,
) -> None:
    pa = project(a, yaw, pitch, dist)
    pb = project(b, yaw, pitch, dist)
    if pa and pb:
        draw.line((pa[0], pa[1], pb[0], pb[1]), fill=color, width=width)


def draw_3d_cube(
    draw: ImageDraw.ImageDraw,
    half: float,
    obj_yaw: float,
    obj_pitch: float,
    offset: np.ndarray,
    cam_yaw: float,
    cam_pitch: float,
    cam_dist: float,
    edge_col: Tuple[int, int, int, int],
    fill_base: Tuple[int, int, int],
    alpha: float,
    edge_w: int = 2,
) -> None:
    raw = [
        np.array([sx * half, sy * half, sz * half], dtype=np.float64)
        for sx in (-1, 1)
        for sy in (-1, 1)
        for sz in (-1, 1)
    ]
    verts = [rot_y(rot_x(v, obj_pitch), obj_yaw) + offset for v in raw]
    faces = [
        (0, 1, 3, 2), (4, 6, 7, 5),
        (0, 4, 5, 1), (2, 3, 7, 6),
        (0, 2, 6, 4), (1, 5, 7, 3),
    ]
    edges = [
        (0, 1), (0, 2), (0, 4), (1, 3), (1, 5), (2, 3),
        (2, 6), (3, 7), (4, 5), (4, 6), (5, 7), (6, 7),
    ]
    light_dir = np.array([0.45, 0.78, 0.42], dtype=np.float64)
    light_dir /= np.linalg.norm(light_dir)

    proj = [project(v, cam_yaw, cam_pitch, cam_dist) for v in verts]
    if any(p is None for p in proj):
        return

    # Painter's sort for subtle shaded translucent faces
    face_list = []
    for f in faces:
        pts3 = [verts[i] for i in f]
        n = np.cross(pts3[1] - pts3[0], pts3[2] - pts3[0])
        nl = np.linalg.norm(n)
        if nl > 1e-6:
            n /= nl
        avg_z = sum(proj[i][2] for i in f) / 4.0
        ndotl = max(0.0, float(abs(np.dot(n, light_dir))))
        face_list.append((avg_z, f, ndotl))
    face_list.sort(key=lambda it: it[0], reverse=True)

    for _, f, ndotl in face_list:
        poly = [(proj[i][0], proj[i][1]) for i in f]
        shade = 0.45 + 0.65 * ndotl
        fc = (
            int(clamp(fill_base[0] * shade, 0, 255)),
            int(clamp(fill_base[1] * shade, 0, 255)),
            int(clamp(fill_base[2] * shade, 0, 255)),
            int(165 * alpha),
        )
        draw.polygon(poly, fill=fc)

    for i, j in edges:
        draw.line((proj[i][0], proj[i][1], proj[j][0], proj[j][1]), fill=edge_col, width=edge_w)


def draw_3d_ring(
    draw: ImageDraw.ImageDraw,
    axis: int,
    radius: float,
    cam_yaw: float,
    cam_pitch: float,
    cam_dist: float,
    color: Tuple[int, int, int, int],
    width: int = 4,
    segments: int = 48,
) -> None:
    pts = []
    for k in range(segments + 1):
        ang = (k / segments) * math.tau
        ca, sa = math.cos(ang) * radius, math.sin(ang) * radius
        if axis == 0:
            v = np.array([0.0, ca, sa])
        elif axis == 1:
            v = np.array([ca, 0.0, sa])
        else:
            v = np.array([ca, sa, 0.0])
        pts.append(project(v, cam_yaw, cam_pitch, cam_dist))
    for k in range(segments):
        p0, p1 = pts[k], pts[k + 1]
        if p0 and p1:
            draw.line((p0[0], p0[1], p1[0], p1[1]), fill=color, width=width)


def render_frame(
    idx: int,
    base_bg: np.ndarray,
    logo_rgba: Image.Image,
    particles: list[dict],
    grain_rng: np.random.Generator,
) -> np.ndarray:
    t = idx / FPS
    img = Image.fromarray(base_bg.copy(), mode="RGB").convert("RGBA")

    # Ambient antique-brass drifting particles (present softly throughout)
    p_alpha = 0.0
    if t < 6.2:
        p_alpha = smoothstep(0.05, 1.4, t) * (1.0 - 0.35 * smoothstep(5.4, 6.2, t))
    elif t < 10.0:
        p_alpha = 0.38
    elif t < 13.0:
        p_alpha = 0.28
    else:
        p_alpha = 0.62 * (1.0 - smoothstep(14.5, 15.0, t))

    p_layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw_particles(p_layer, particles, t, p_alpha)
    img = Image.alpha_composite(img, p_layer)

    overlay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(overlay, "RGBA")

    # =========================================================================
    # BEAT 1 — 0.0s to 3.0s: Graphite + Brass Particles + HORIZON ENGINE Reveal
    # =========================================================================
    if t < 3.45:
        in_a = smoothstep(0.35, 1.35, t)
        out_a = 1.0 - smoothstep(2.65, 3.25, t)
        a = in_a * out_a
        if a > 0.005:
            # Subtle horizontal brass light-sweep bar
            line_w = 680.0 * ease_out_cubic((t - 0.25) / 1.15)
            d.line(
                (W * 0.5 - line_w, H * 0.5 + 78, W * 0.5 + line_w, H * 0.5 + 78),
                fill=(*BRASS, int(190 * a)),
                width=2,
            )
            # Soft diagonal lighting sweep across the wordmark
            sweep_x = -400.0 + (W + 800.0) * ease_in_out_cubic((t - 0.55) / 1.9)
            glow_band = Image.new("RGBA", (W, H), (0, 0, 0, 0))
            gd = ImageDraw.Draw(glow_band, "RGBA")
            gd.polygon(
                [
                    (sweep_x - 220, 0),
                    (sweep_x + 110, 0),
                    (sweep_x - 160, H),
                    (sweep_x - 490, H),
                ],
                fill=(*BRASS_BRIGHT, int(24 * a)),
            )
            glow_band = glow_band.filter(ImageFilter.GaussianBlur(radius=48))
            img = Image.alpha_composite(img, glow_band)

            # Logo mark floating gently above wordmark
            logo_sz = 148
            ly = int(H * 0.5 - 122 + (1.0 - ease_out_cubic((t - 0.2) / 1.1)) * 28)
            lg = logo_rgba.resize((logo_sz, logo_sz), Image.Resampling.LANCZOS)
            lg_a = lg.split()[3].point(lambda px: int(px * a))
            lg.putalpha(lg_a)
            overlay.alpha_composite(lg, (W // 2 - logo_sz // 2, ly - logo_sz // 2))

            # Wide-tracked wordmark
            drift_y = (1.0 - ease_out_cubic((t - 0.45) / 1.1)) * 22
            tracking = 18.0 + (1.0 - ease_out_cubic((t - 0.45) / 1.6)) * 12.0
            draw_tracked_text(
                d, W * 0.5, H * 0.5 + 16 + drift_y,
                "HORIZON ENGINE", FONTS["hero_title"], (*SILVER_BRIGHT, int(255 * a)), tracking=tracking
            )
            draw_tracked_text(
                d, W * 0.5, H * 0.5 + 118 + drift_y * 0.5,
                "LIGHTWEIGHT 3D GAME ENGINE", FONTS["hud_small"], (*BRASS_BRIGHT, int(195 * a)), tracking=7.5
            )

    # =========================================================================
    # BEAT 2 — 3.0s to 6.0s: BEYOND IMAGINATION.
    # =========================================================================
    if 2.75 < t < 6.25:
        in_a = smoothstep(2.95, 3.70, t)
        out_a = 1.0 - smoothstep(5.45, 6.10, t)
        a = in_a * out_a
        if a > 0.005:
            # Foreshadowing horizon perspective line
            grid_a = int(62 * a * smoothstep(3.6, 5.4, t))
            if grid_a > 2:
                hy = H * 0.68
                d.line((W * 0.14, hy, W * 0.86, hy), fill=(*BRASS, grid_a + 30), width=1)
                for i in range(-6, 7):
                    d.line((W * 0.5 + i * 42, hy, W * 0.5 + i * 195, H), fill=(*BRASS_DIM, grid_a), width=1)

            bar_w = 180.0 * ease_out_cubic((t - 2.95) / 0.85)
            d.line((W * 0.5 - bar_w, H * 0.5 - 64, W * 0.5 + bar_w, H * 0.5 - 64), fill=(*BRASS, int(220 * a)), width=2)
            d.line((W * 0.5 - bar_w, H * 0.5 + 64, W * 0.5 + bar_w, H * 0.5 + 64), fill=(*BRASS, int(150 * a)), width=1)

            track = 11.0 + 9.0 * (1.0 - ease_out_cubic((t - 2.95) / 1.5))
            draw_tracked_text(
                d, W * 0.5, H * 0.5 - 2,
                "BEYOND IMAGINATION.", FONTS["tagline"], (*SILVER_BRIGHT, int(255 * a)), tracking=track
            )

    # =========================================================================
    # BEAT 3 — 6.0s to 10.0s: 3D-Inspired Editor Viewport Showcase
    # (Original abstract 3D gizmo/grid visualization — NOT a fake screenshot)
    # =========================================================================
    if 5.75 < t < 10.25:
        in_a = smoothstep(5.90, 6.45, t)
        out_a = 1.0 - smoothstep(9.65, 10.15, t)
        a = in_a * out_a
        if a > 0.005:
            lt = t - 6.0
            cam_yaw = 0.52 + lt * 0.36
            cam_pitch = 0.36 + math.sin(lt * 0.55) * 0.06
            cam_dist = 7.4 - ease_in_out_cubic(clamp(lt / 4.0)) * 0.9

            # Subtle dark viewport frame & corner brackets
            fx0, fy0, fx1, fy1 = 150, 96, W - 150, H - 96
            d.rectangle((fx0, fy0, fx1, fy1), outline=(*CHARCOAL, int(220 * a)), width=2)
            bl = 32
            bc = (*BRASS, int(220 * a))
            for cx, cy, dx, dy in [
                (fx0, fy0, 1, 1), (fx1, fy0, -1, 1), (fx0, fy1, 1, -1), (fx1, fy1, -1, -1)
            ]:
                d.line((cx, cy, cx + dx * bl, cy), fill=bc, width=3)
                d.line((cx, cy, cx, cy + dy * bl), fill=bc, width=3)

            # 3D Perspective ground grid (y = -1.55)
            gy = -1.55
            for g in range(-7, 8):
                is_axis = g == 0
                col = (*BRASS, int(92 * a)) if is_axis else (*SILVER_MUTED, int(44 * a))
                draw_3d_line(d, np.array([g * 0.9, gy, -6.3]), np.array([g * 0.9, gy, 6.3]), cam_yaw, cam_pitch, cam_dist, col, 2 if is_axis else 1)
                draw_3d_line(d, np.array([-6.3, gy, g * 0.9]), np.array([6.3, gy, g * 0.9]), cam_yaw, cam_pitch, cam_dist, col, 2 if is_axis else 1)

            # Hero 3D cube + subtle secondary orbiting monoliths
            pulse_scale = 1.0 + (0.09 * math.sin((lt - 2.66) * 3.8) if lt >= 2.66 else 0.0)
            obj_rot = (lt - 1.33) * 0.95 if (1.33 <= lt < 2.66) else 0.35
            draw_3d_cube(
                d, 0.92 * pulse_scale, obj_rot, 0.14 * math.sin(lt * 1.1),
                np.array([0.0, 0.0, 0.0]),
                cam_yaw, cam_pitch, cam_dist,
                edge_col=(*BRASS_BRIGHT, int(235 * a)),
                fill_base=(46, 44, 40),
                alpha=a * 0.9,
                edge_w=3,
            )
            # Inner accent wireframe core
            draw_3d_cube(
                d, 0.42, -lt * 0.7, lt * 0.45,
                np.array([0.0, 0.0, 0.0]),
                cam_yaw, cam_pitch, cam_dist,
                edge_col=(*SILVER, int(135 * a)),
                fill_base=(165, 130, 62),
                alpha=a * 0.32,
                edge_w=2,
            )
            # Orbiting secondary cube
            ang = lt * 0.85
            draw_3d_cube(
                d, 0.28, -ang, 0.25,
                np.array([math.cos(ang) * 2.55, 0.25 + math.sin(ang * 1.7) * 0.32, math.sin(ang) * 2.55]),
                cam_yaw, cam_pitch, cam_dist,
                edge_col=(*SILVER, int(190 * a)),
                fill_base=(56, 58, 64),
                alpha=a * 0.78,
                edge_w=2,
            )

            # Gizmo showcase cycling Move -> Rotate (48-seg rings) -> Scale (uniform center cube)
            origin = np.array([0.0, 0.0, 0.0])
            if lt < 1.33:
                tool_label = "TOOL: MOVE  ·  AXIS-CONSTRAINED TRANSLATION"
                giz_len = 2.05
                for axis_vec, col in [
                    (np.array([giz_len, 0, 0]), (*AXIS_X, int(245 * a))),
                    (np.array([0, giz_len, 0]), (*AXIS_Y, int(245 * a))),
                    (np.array([0, 0, giz_len]), (*AXIS_Z, int(245 * a))),
                ]:
                    draw_3d_line(d, origin, axis_vec, cam_yaw, cam_pitch, cam_dist, col, 5)
                    tip = project(axis_vec, cam_yaw, cam_pitch, cam_dist)
                    if tip:
                        d.ellipse((tip[0] - 8, tip[1] - 8, tip[0] + 8, tip[1] + 8), fill=col)
            elif lt < 2.66:
                tool_label = "TOOL: ROTATE  ·  48-SEGMENT 3D RINGS"
                draw_3d_ring(d, 0, 1.72, cam_yaw, cam_pitch, cam_dist, (*AXIS_X, int(235 * a)), width=4, segments=48)
                draw_3d_ring(d, 1, 1.72, cam_yaw, cam_pitch, cam_dist, (*AXIS_Y, int(235 * a)), width=4, segments=48)
                draw_3d_ring(d, 2, 1.72, cam_yaw, cam_pitch, cam_dist, (*AXIS_Z, int(235 * a)), width=4, segments=48)
            else:
                tool_label = "TOOL: SCALE  ·  AXIS & UNIFORM HANDLE"
                giz_len = 1.95 * pulse_scale
                for axis_vec, col in [
                    (np.array([giz_len, 0, 0]), (*AXIS_X, int(245 * a))),
                    (np.array([0, giz_len, 0]), (*AXIS_Y, int(245 * a))),
                    (np.array([0, 0, giz_len]), (*AXIS_Z, int(245 * a))),
                ]:
                    draw_3d_line(d, origin, axis_vec, cam_yaw, cam_pitch, cam_dist, col, 4)
                    tip = project(axis_vec, cam_yaw, cam_pitch, cam_dist)
                    if tip:
                        d.rectangle((tip[0] - 8, tip[1] - 8, tip[0] + 8, tip[1] + 8), fill=col)
                ctr = project(origin, cam_yaw, cam_pitch, cam_dist)
                if ctr:
                    d.rectangle((ctr[0] - 11, ctr[1] - 11, ctr[0] + 11, ctr[1] + 11), fill=(*BRASS_BRIGHT, int(245 * a)))

            # Clean restrained HUD annotations
            d.text((fx0 + 28, fy0 + 22), "HORIZON STUDIO  ·  3D VIEWPORT VISUALIZATION", font=FONTS["hud_label"], fill=(*BRASS_BRIGHT, int(230 * a)))
            d.text((fx1 - 365, fy0 + 24), "OPENGL 3.3 CORE  ·  v0.32.0", font=FONTS["hud_small"], fill=(*SILVER_MUTED, int(210 * a)))
            d.text((fx0 + 28, fy1 - 44), tool_label, font=FONTS["hud_small"], fill=(*SILVER, int(225 * a)))
            d.text((fx1 - 418, fy1 - 44), "STYLIZED CONCEPT VISUAL (NOT A CAPTURE)", font=FONTS["hud_small"], fill=(*SILVER_MUTED, int(145 * a)))

    # =========================================================================
    # BEAT 4 — 10.0s to 13.0s: 4 Kinetic Technology Cuts
    # =========================================================================
    if 9.95 < t < 13.05:
        pillars = [
            (10.00, 10.75, "C++20", "NATIVE CORE ARCHITECTURE"),
            (10.75, 11.50, "OPENGL 3.3", "INTEGRATED GPU FRIENDLY"),
            (11.50, 12.25, "C# SCRIPTING", ".NET 8+ CORECLR  ·  C-ABI v2"),
            (12.25, 13.00, "FREE AND OPEN SOURCE", "MIT LICENSE"),
        ]
        for p0, p1, title, sub in pillars:
            if p0 <= t < p1:
                u = (t - p0) / (p1 - p0)
                a = smoothstep(0.0, 0.22, u) * (1.0 - smoothstep(0.76, 1.0, u))
                slide_y = (1.0 - ease_out_cubic(min(1.0, u * 2.4))) * 26.0
                bw = 240.0 * ease_out_cubic(min(1.0, u * 2.2))
                d.line((W * 0.5 - bw, H * 0.5 + 32, W * 0.5 + bw, H * 0.5 + 32), fill=(*BRASS, int(225 * a)), width=2)
                draw_tracked_text(
                    d, W * 0.5, H * 0.5 - 32 + slide_y,
                    title, FONTS["pillar_big"], (*SILVER_BRIGHT, int(255 * a)), tracking=7.0
                )
                draw_tracked_text(
                    d, W * 0.5, H * 0.5 + 72 + slide_y * 0.5,
                    sub, FONTS["pillar_sub"], (*BRASS_BRIGHT, int(230 * a)), tracking=5.5
                )

    # =========================================================================
    # BEAT 5 — 13.0s to 15.0s: Final Logo Reveal
    # =========================================================================
    if t >= 12.90:
        in_a = smoothstep(13.00, 13.52, t)
        out_a = 1.0 - smoothstep(14.58, 15.00, t)
        a = in_a * out_a
        if a > 0.005:
            # Subtle brass pulse ring behind final emblem
            ring_u = clamp((t - 13.0) / 1.45)
            ring_r = 95.0 + ring_u * 135.0
            ring_a = int(125 * (1.0 - ring_u) * a)
            if ring_a > 2:
                d.ellipse(
                    (W * 0.5 - ring_r, H * 0.5 - 120 - ring_r, W * 0.5 + ring_r, H * 0.5 - 120 + ring_r),
                    outline=(*BRASS, ring_a),
                    width=2,
                )

            logo_sz = 166
            ly = int(H * 0.5 - 120)
            lg = logo_rgba.resize((logo_sz, logo_sz), Image.Resampling.LANCZOS)
            lg.putalpha(lg.split()[3].point(lambda px: int(px * a)))
            overlay.alpha_composite(lg, (W // 2 - logo_sz // 2, ly - logo_sz // 2))

            draw_tracked_text(
                d, W * 0.5, H * 0.5 + 18,
                "HORIZON ENGINE", FONTS["hero_title"], (*SILVER_BRIGHT, int(255 * a)), tracking=14.0
            )
            d.line((W * 0.5 - 240, H * 0.5 + 78, W * 0.5 + 240, H * 0.5 + 78), fill=(*BRASS, int(200 * a)), width=2)
            draw_tracked_text(
                d, W * 0.5, H * 0.5 + 118,
                "VERSION 0.32.0", FONTS["ver"], (*BRASS_BRIGHT, int(250 * a)), tracking=9.0
            )
            draw_tracked_text(
                d, W * 0.5, H * 0.5 + 168,
                "horizon-development.pages.dev", FONTS["url"], (*SILVER, int(225 * a)), tracking=2.0
            )

    img = Image.alpha_composite(img, overlay).convert("RGB")
    arr = np.asarray(img, dtype=np.int16)

    # Very subtle anti-banding film grain (±2 levels)
    grain = grain_rng.integers(-2, 3, size=(H, W, 1), dtype=np.int16)
    arr = np.clip(arr + grain, 0, 255).astype(np.uint8)
    return arr


def main() -> None:
    if not LOGO_PATH.exists():
        raise FileNotFoundError(f"Logo missing: {LOGO_PATH}")
    if not AUDIO_PATH.exists():
        raise FileNotFoundError(f"Audio missing: {AUDIO_PATH} — run generate_audio.py first")

    PREVIEWS.mkdir(parents=True, exist_ok=True)
    base_bg = build_base_background()
    logo_rgba = Image.open(LOGO_PATH).convert("RGBA")
    particles = make_particles(95)
    grain_rng = np.random.default_rng(77)

    ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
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
        "-crf", "18",
        "-pix_fmt", "yuv420p",
        "-movflags", "+faststart",
        "-c:a", "aac",
        "-b:a", "192k",
        "-shortest",
        str(OUT_MP4),
    ]

    preview_indices = {
        45: "01_opening_1.5s.png",
        135: "02_tagline_4.5s.png",
        245: "03_viewport_8.2s.png",
        336: "04_pillars_11.2s.png",
        412: "05_final_13.7s.png",
    }

    t0 = time.perf_counter()
    proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stderr=subprocess.PIPE)
    assert proc.stdin is not None
    try:
        for i in range(TOTAL_FRAMES):
            frame = render_frame(i, base_bg, logo_rgba, particles, grain_rng)
            proc.stdin.write(frame.tobytes())
            if i in preview_indices:
                Image.fromarray(frame).save(PREVIEWS / preview_indices[i])
            if (i + 1) % 90 == 0 or i == TOTAL_FRAMES - 1:
                elapsed = time.perf_counter() - t0
                print(f"  Rendered {i + 1}/{TOTAL_FRAMES} frames ({(i + 1) / FPS:.1f}s) in {elapsed:.1f}s", flush=True)
    finally:
        proc.stdin.close()

    stderr = proc.stderr.read().decode("utf-8", errors="replace") if proc.stderr else ""
    rc = proc.wait()
    if rc != 0:
        print(stderr)
        raise RuntimeError(f"ffmpeg failed with exit code {rc}")

    size = OUT_MP4.stat().st_size
    print(f"SUCCESS: {OUT_MP4} ({size:,} bytes, {size / (1024 * 1024):.2f} MB)")


if __name__ == "__main__":
    main()
