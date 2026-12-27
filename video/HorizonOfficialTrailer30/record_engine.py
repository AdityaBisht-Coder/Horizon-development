"""Automates real Win32 mouse/keyboard interaction with the actual running
Horizon Engine v0.32.0 application and records genuine window footage via
FFmpeg gdigrab.

Outputs:
  video/HorizonOfficialTrailer30/recordings/raw_showcase.mp4
  video/HorizonOfficialTrailer30/recordings/cues.json
  video/HorizonOfficialTrailer30/recordings/check_*.png (keyframe QA stills)

Zero fabricated frames: every pixel comes directly from Horizon.exe OpenGL 3.3 output.
"""

from __future__ import annotations

import ctypes
import json
import subprocess
import time
from ctypes import wintypes
from pathlib import Path

import imageio_ffmpeg
from PIL import Image

ROOT = Path(__file__).resolve().parent
REPO_ROOT = ROOT.parent.parent
HORIZON_EXE = REPO_ROOT / "dist" / "HorizonEngine-v0.32.0" / "Horizon.exe"
SHOWCASE_DIR = ROOT / "showcase"
SHOWCASE_SCENE = SHOWCASE_DIR / "horizon_showcase.hscene"
RECORDINGS = ROOT / "recordings"
RAW_MP4 = RECORDINGS / "raw_showcase.mp4"
CUES_JSON = RECORDINGS / "cues.json"

user32 = ctypes.windll.user32
user32.SetProcessDPIAware()

# Win32 mouse constants
MOUSEEVENTF_LEFTDOWN = 0x0002
MOUSEEVENTF_LEFTUP = 0x0004
MOUSEEVENTF_RIGHTDOWN = 0x0008
MOUSEEVENTF_RIGHTUP = 0x0010
MOUSEEVENTF_MIDDLEDOWN = 0x0020
MOUSEEVENTF_MIDDLEUP = 0x0040
MOUSEEVENTF_WHEEL = 0x0800
SW_RESTORE = 9
HWND_TOP = 0
SWP_SHOWWINDOW = 0x0040


class POINT(ctypes.Structure):
    _fields_ = [("x", ctypes.c_long), ("y", ctypes.c_long)]


def find_horizon_window(pid: int, timeout: float = 12.0) -> int:
    deadline = time.time() + timeout
    WNDENUMPROC = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    while time.time() < deadline:
        found = []

        def cb(hwnd, _):
            wpid = wintypes.DWORD()
            user32.GetWindowThreadProcessId(hwnd, ctypes.byref(wpid))
            if wpid.value == pid and user32.IsWindowVisible(hwnd):
                r = wintypes.RECT()
                user32.GetClientRect(hwnd, ctypes.byref(r))
                if (r.right - r.left) >= 640 and (r.bottom - r.top) >= 360:
                    found.append(hwnd)
            return True

        user32.EnumWindows(WNDENUMPROC(cb), 0)
        if found:
            return found[0]
        time.sleep(0.2)
    raise RuntimeError("Could not find visible Horizon Engine window")


def client_to_screen(hwnd: int, cx: int, cy: int) -> tuple[int, int]:
    pt = POINT(int(cx), int(cy))
    user32.ClientToScreen(hwnd, ctypes.byref(pt))
    return pt.x, pt.y


def move_smooth(hwnd: int, x0: float, y0: float, x1: float, y1: float, dur: float, steps: int = 36) -> None:
    if steps < 1:
        sx, sy = client_to_screen(hwnd, int(x1), int(y1))
        user32.SetCursorPos(sx, sy)
        return
    dt = dur / steps
    for i in range(1, steps + 1):
        u = i / steps
        # Smooth ease in-out for natural human-like motion
        s = u * u * (3.0 - 2.0 * u)
        cx = x0 + (x1 - x0) * s
        cy = y0 + (y1 - y0) * s
        sx, sy = client_to_screen(hwnd, int(round(cx)), int(round(cy)))
        user32.SetCursorPos(sx, sy)
        time.sleep(dt)


def click(hwnd: int, cx: int, cy: int, pause_before: float = 0.14) -> tuple[int, int]:
    sx, sy = client_to_screen(hwnd, cx, cy)
    user32.SetCursorPos(sx, sy)
    time.sleep(pause_before)
    user32.mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0)
    time.sleep(0.06)
    user32.mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0)
    return cx, cy


def drag(hwnd: int, x0: int, y0: int, x1: int, y1: int, dur: float, btn: str = "right", hold_after: float = 0.12) -> tuple[int, int]:
    down_flag, up_flag = {
        "left": (MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP),
        "right": (MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP),
        "middle": (MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_MIDDLEUP),
    }[btn]
    sx, sy = client_to_screen(hwnd, x0, y0)
    user32.SetCursorPos(sx, sy)
    time.sleep(0.09)
    user32.mouse_event(down_flag, 0, 0, 0, 0)
    time.sleep(0.05)
    move_smooth(hwnd, x0, y0, x1, y1, dur, steps=max(12, int(dur * 60)))
    time.sleep(hold_after)
    user32.mouse_event(up_flag, 0, 0, 0, 0)
    return x1, y1


def wheel_smooth(hwnd: int, cx: int, cy: int, ticks: int, dur: float) -> None:
    sx, sy = client_to_screen(hwnd, cx, cy)
    user32.SetCursorPos(sx, sy)
    time.sleep(0.06)
    steps = abs(ticks)
    delta = 120 if ticks > 0 else -120
    dt = dur / max(1, steps)
    for _ in range(steps):
        user32.mouse_event(MOUSEEVENTF_WHEEL, 0, 0, ctypes.c_ulong(delta & 0xFFFFFFFF).value, 0)
        time.sleep(dt)


def bring_to_front(hwnd: int) -> None:
    user32.ShowWindow(hwnd, SW_RESTORE)
    # Position window comfortably inside 1440x900 desktop
    user32.SetWindowPos(hwnd, HWND_TOP, 70, 55, 0, 0, 0x0001 | SWP_SHOWWINDOW)  # SWP_NOSIZE
    user32.SetForegroundWindow(hwnd)
    user32.BringWindowToTop(hwnd)


def main() -> None:
    RECORDINGS.mkdir(parents=True, exist_ok=True)
    if not HORIZON_EXE.exists():
        raise FileNotFoundError(f"Missing Horizon executable: {HORIZON_EXE}")
    if not SHOWCASE_SCENE.exists():
        raise FileNotFoundError(f"Missing showcase scene: {SHOWCASE_SCENE}")

    print("Launching real Horizon Engine v0.32.0...", flush=True)
    hproc = subprocess.Popen(
        [str(HORIZON_EXE), "--scene", str(SHOWCASE_SCENE)],
        cwd=str(SHOWCASE_DIR),
    )

    ffproc = None
    try:
        hwnd = find_horizon_window(hproc.pid)
        time.sleep(0.6)
        bring_to_front(hwnd)
        time.sleep(2.4)

        # Verify window client size
        cr = wintypes.RECT()
        user32.GetClientRect(hwnd, ctypes.byref(cr))
        cw, ch = cr.right - cr.left, cr.bottom - cr.top
        print(f"Real Horizon window HWND={hwnd} client={cw}x{ch}", flush=True)

        # Switch bottom tab to Graphics & Lighting first so initial establishing shot looks rich
        click(hwnd, 525, 506)
        time.sleep(0.25)
        # Park cursor subtly outside viewport (Inspector neutral zone)
        sx, sy = client_to_screen(hwnd, 1140, 320)
        user32.SetCursorPos(sx, sy)
        time.sleep(0.4)

        # Start FFmpeg gdigrab recording of the REAL Horizon Engine window
        ff = imageio_ffmpeg.get_ffmpeg_exe()
        cmd = [
            ff, "-y",
            "-f", "gdigrab",
            "-framerate", "30",
            "-draw_mouse", "1",
            "-i", f"hwnd={hwnd}",
            "-c:v", "libx264",
            "-preset", "ultrafast",
            "-crf", "14",
            "-pix_fmt", "yuv420p",
            str(RAW_MP4),
        ]
        ffproc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        t_start = time.perf_counter()

        def mark(name: str) -> float:
            ts = round(time.perf_counter() - t_start, 3)
            cues[name] = ts
            print(f"  [{ts:6.2f}s] {name}", flush=True)
            return ts

        cues: dict[str, float] = {}
        time.sleep(0.7)  # Allow gdigrab encoder to lock steady frames

        # ---- 1. Establishing Clean Hero Shot (full real editor) ----
        mark("establish_start")
        time.sleep(3.8)
        mark("establish_end")

        # ---- 2. Genuine Left-Click Viewport Selection on HeroMonolith ----
        mark("select_start")
        move_smooth(hwnd, 1140, 320, 610, 260, 0.55)
        click(hwnd, 610, 260, pause_before=0.10)  # Ray-pick HeroMonolith directly!
        time.sleep(1.3)
        mark("select_end")

        # ---- 3. Genuine RMB Orbit (right-click + drag) ----
        mark("orbit_start")
        drag(hwnd, 760, 250, 560, 232, 1.35, btn="right", hold_after=0.08)
        drag(hwnd, 560, 232, 710, 262, 1.35, btn="right", hold_after=0.10)
        time.sleep(0.35)
        mark("orbit_end")

        # ---- 4. Genuine MMB Pan (middle-click + drag) ----
        mark("pan_start")
        drag(hwnd, 700, 260, 600, 260, 0.95, btn="middle", hold_after=0.08)
        drag(hwnd, 600, 260, 690, 256, 0.95, btn="middle", hold_after=0.08)
        mark("pan_end")

        # ---- 5. Genuine Mouse Wheel Zoom ----
        mark("zoom_start")
        wheel_smooth(hwnd, 614, 280, +6, 0.95)
        time.sleep(0.25)
        wheel_smooth(hwnd, 614, 280, -3, 0.65)
        time.sleep(0.25)
        mark("zoom_end")

        # Reset framing nicely via Reset button or Focus so gizmo is dead-center!
        click(hwnd, 713, 40)  # Focus selected HeroMonolith!
        time.sleep(0.55)

        # ---- 6. Genuine Move Gizmo (ensure Move active) ----
        mark("move_gizmo_start")
        click(hwnd, 314, 40)  # Move tool
        time.sleep(0.5)
        # Re-select HeroMonolith via Hierarchy row 7 just in case Focus didn't keep it
        click(hwnd, 120, 334)
        time.sleep(0.45)
        # Also nudge cursor subtly onto the vertical green Y shaft above HeroMonolith center (~614, 240 -> 614, 195)
        move_smooth(hwnd, 120, 334, 614, 232, 0.4)
        time.sleep(0.25)
        drag(hwnd, 614, 232, 614, 178, 1.15, btn="left", hold_after=0.12)
        drag(hwnd, 614, 178, 614, 224, 0.95, btn="left", hold_after=0.12)
        mark("move_gizmo_end")

        # ---- 7. Genuine Rotate Gizmo (48-segment 3D rings) ----
        mark("rotate_gizmo_start")
        click(hwnd, 373, 40)  # Rotate tool
        time.sleep(0.85)      # Let viewer clearly see the 48-segment X/Y/Z rings!
        # Move onto green Y-ring / outer ring area and drag around smoothly
        move_smooth(hwnd, 373, 40, 682, 278, 0.45)
        drag(hwnd, 682, 278, 645, 220, 1.35, btn="left", hold_after=0.12)
        time.sleep(0.5)
        mark("rotate_gizmo_end")

        # ---- 8. Genuine Scale Gizmo (3D end cubes + brass uniform center handle) ----
        mark("scale_gizmo_start")
        click(hwnd, 435, 40)  # Scale tool
        time.sleep(0.85)      # Let viewer clearly see the Scale handles + brass center cube!
        move_smooth(hwnd, 435, 40, 614, 284, 0.45)
        drag(hwnd, 614, 284, 650, 260, 1.10, btn="left", hold_after=0.15)
        time.sleep(0.5)
        mark("scale_gizmo_end")

        # ---- 9. Technology Tabs: Profiler, C# Scripting, Graphics & Lighting ----
        mark("tab_profiler_start")
        click(hwnd, 181, 506)  # Profiler
        move_smooth(hwnd, 181, 506, 860, 560, 0.3)
        time.sleep(2.1)
        mark("tab_profiler_end")

        mark("tab_csharp_start")
        click(hwnd, 273, 506)  # C# Scripting
        move_smooth(hwnd, 273, 506, 860, 560, 0.3)
        time.sleep(2.1)
        mark("tab_csharp_end")

        mark("tab_graphics_start")
        click(hwnd, 525, 506)  # Graphics & Lighting
        move_smooth(hwnd, 525, 506, 860, 560, 0.3)
        time.sleep(2.1)
        mark("tab_graphics_end")

        # ---- 10. Closing Hero Orbit Shot (clean viewport, Select tool, gentle orbit) ----
        mark("hero_outro_start")
        click(hwnd, 255, 40)   # Select tool (clean, no gizmo clutter)
        click(hwnd, 772, 40)   # Reset camera
        time.sleep(0.35)
        drag(hwnd, 760, 250, 670, 238, 2.2, btn="right", hold_after=0.15)
        drag(hwnd, 670, 238, 615, 246, 2.2, btn="right", hold_after=0.15)
        time.sleep(0.8)
        mark("hero_outro_end")

        total_dur = round(time.perf_counter() - t_start, 3)
        cues["total_duration"] = total_dur
        CUES_JSON.write_text(json.dumps(cues, indent=2), encoding="utf-8")

        # Stop ffmpeg cleanly via 'q'
        if ffproc.stdin:
            ffproc.stdin.write(b"q\n")
            ffproc.stdin.flush()
            ffproc.stdin.close()
        stderr = ffproc.stderr.read().decode("utf-8", errors="replace") if ffproc.stderr else ""
        rc = ffproc.wait(timeout=10)
        print(f"FFmpeg recording finished rc={rc}, size={RAW_MP4.stat().st_size:,} bytes, dur={total_dur:.2f}s", flush=True)
        if rc != 0:
            print(stderr[-800:])
            raise RuntimeError(f"FFmpeg recording failed rc={rc}")

        # Extract QA stills at key timestamps
        for label, key in [
            ("01_establish", "establish_start"),
            ("02_selected", "select_end"),
            ("03_orbit", "orbit_end"),
            ("04_move", "move_gizmo_end"),
            ("05_rotate", "rotate_gizmo_start"),
            ("06_scale", "scale_gizmo_start"),
            ("07_profiler", "tab_profiler_start"),
            ("08_csharp", "tab_csharp_start"),
            ("09_graphics", "tab_graphics_start"),
            ("10_outro", "hero_outro_end"),
        ]:
            ts = cues[key] + (1.2 if "start" in key else -0.2)
            out_png = RECORDINGS / f"check_{label}.png"
            subprocess.run([ff, "-y", "-ss", f"{max(0.1, ts):.2f}", "-i", str(RAW_MP4), "-frames:v", "1", str(out_png)], capture_output=True)
        print("Extracted QA stills in recordings/check_*.png", flush=True)

    finally:
        if ffproc and ffproc.poll() is None:
            ffproc.terminate()
        hproc.terminate()
        try:
            hproc.wait(timeout=4)
        except Exception:
            hproc.kill()


if __name__ == "__main__":
    main()
