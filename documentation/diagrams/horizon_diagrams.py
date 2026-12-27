"""Original vector diagrams for the Horizon Engine Official Documentation Handbook.
Drawn strictly with ReportLab vector primitives using the official Horizon Studio palette:
  Graphite #16171A | Dark Charcoal #1F2126 | Antique Brass #C59B4E | Warm Silver #C8C4BC
"""

from reportlab.lib import colors
from reportlab.platypus import Flowable

GRAPHITE = colors.HexColor("#16171A")
CHARCOAL = colors.HexColor("#1F2126")
CHARCOAL_LIGHT = colors.HexColor("#2A2D34")
BRASS = colors.HexColor("#C59B4E")
BRASS_LIGHT = colors.HexColor("#DFB96E")
BRASS_SOFT = colors.HexColor("#F5EFE2")
SILVER = colors.HexColor("#C8C4BC")
SILVER_DARK = colors.HexColor("#5B5E66")
TEXT_DARK = colors.HexColor("#1E2025")
TEXT_MUTED = colors.HexColor("#555962")
CARD_BG = colors.HexColor("#F6F5F1")
BORDER_LIGHT = colors.HexColor("#D8D4CB")
WHITE = colors.white


def _box(c, x, y, w, h, title, subtitle="", fill=CHARCOAL, stroke=BRASS,
         title_col=WHITE, sub_col=SILVER, r=5, lw=1.1, title_size=8.2, sub_size=6.6):
    c.setFillColor(fill)
    c.setStrokeColor(stroke)
    c.setLineWidth(lw)
    c.roundRect(x, y, w, h, r, stroke=1, fill=1)
    if subtitle:
        c.setFillColor(title_col)
        c.setFont("HorizonSans-Bold", title_size)
        c.drawCentredString(x + w / 2, y + h / 2 + 2.5, title)
        c.setFillColor(sub_col)
        c.setFont("HorizonSans", sub_size)
        lines = subtitle.split("\n")
        sy = y + h / 2 - 7.5
        for ln in lines:
            c.drawCentredString(x + w / 2, sy, ln)
            sy -= sub_size + 1.8
    else:
        c.setFillColor(title_col)
        c.setFont("HorizonSans-Bold", title_size)
        c.drawCentredString(x + w / 2, y + h / 2 - title_size * 0.32, title)


def _arrow(c, x1, y1, x2, y2, color=BRASS, lw=1.3, head=5.0, dashed=False):
    c.saveState()
    c.setStrokeColor(color)
    c.setFillColor(color)
    c.setLineWidth(lw)
    if dashed:
        c.setDash(3, 2.5)
    c.line(x1, y1, x2, y2)
    c.setDash()
    import math
    ang = math.atan2(y2 - y1, x2 - x1)
    p = c.beginPath()
    p.moveTo(x2, y2)
    p.lineTo(x2 - head * math.cos(ang - 0.42), y2 - head * math.sin(ang - 0.42))
    p.lineTo(x2 - head * math.cos(ang + 0.42), y2 - head * math.sin(ang + 0.42))
    p.close()
    c.drawPath(p, stroke=0, fill=1)
    c.restoreState()


def _bi_arrow(c, x1, y1, x2, y2, color=BRASS, lw=1.2):
    _arrow(c, x1, y1, x2, y2, color=color, lw=lw, head=4.2)
    _arrow(c, x2, y2, x1, y1, color=color, lw=lw, head=4.2)


class DiagramFlowable(Flowable):
    def __init__(self, width, height, caption, draw_fn):
        super().__init__()
        self.width = width
        self.height = height
        self.caption = caption
        self._draw_fn = draw_fn
        self.spaceBefore = 8
        self.spaceAfter = 10

    def wrap(self, availWidth, availHeight):
        return self.width, self.height + (16 if self.caption else 0)

    def draw(self):
        c = self.canv
        c.saveState()
        cap_offset = 16 if self.caption else 0
        c.translate(0, cap_offset)
        # Subtle card frame
        c.setFillColor(CARD_BG)
        c.setStrokeColor(BORDER_LIGHT)
        c.setLineWidth(0.8)
        c.roundRect(0, 0, self.width, self.height, 6, stroke=1, fill=1)
        self._draw_fn(c, self.width, self.height)
        c.restoreState()
        if self.caption:
            c.setFillColor(TEXT_MUTED)
            c.setFont("HorizonSans-Italic", 7.8)
            c.drawCentredString(self.width / 2, 4, self.caption)


def diagram_architecture(w=480):
    h = 228

    def draw(c, W, H):
        # Top row: Presentation layers
        _box(c, 18, H - 54, 212, 38, "Horizon Studio Editor", "Dear ImGui v1.91.9b  |  Gizmos  |  Undo/Redo", fill=CHARCOAL, stroke=BRASS)
        _box(c, 250, H - 54, 212, 38, "Standalone Game Runtime", "--game <project.hproj>  |  No Editor Chrome", fill=CHARCOAL, stroke=SILVER)

        # Middle container: Native C++20 Core
        c.setFillColor(GRAPHITE)
        c.setStrokeColor(BRASS)
        c.setLineWidth(1.2)
        c.roundRect(18, 66, W - 36, 92, 6, stroke=1, fill=1)
        c.setFillColor(BRASS_LIGHT)
        c.setFont("HorizonSans-Bold", 7.6)
        c.drawString(28, 144, "NATIVE C++20 ENGINE CORE  (Horizon.exe)")

        sub_w = 102
        sub_h = 30
        gap = 8
        sx = 28
        top_y = 108
        bot_y = 74
        top_row = [
            ("Renderer", "OpenGL 3.3 Core / PBR"),
            ("Scene & World", "GameObject + IDs"),
            ("PhysicsWorld", "Spatial Grid + Shapes"),
            ("AudioEngine", "WAV / WinMM Channels"),
        ]
        bot_row = [
            ("AssetManager", "GUID Registry / OBJ"),
            ("Input & Camera", "GLFW 3.4 / InputMap"),
            ("Project & Build", ".hproj / Staged Export"),
            ("ScriptEngine", "C-ABI v2 / hostfxr"),
        ]
        for i, (t, s) in enumerate(top_row):
            _box(c, sx + i * (sub_w + gap), top_y, sub_w, sub_h, t, s, fill=CHARCOAL_LIGHT, stroke=SILVER_DARK, r=4, lw=0.8, title_size=7.4, sub_size=6.0)
        for i, (t, s) in enumerate(bot_row):
            _box(c, sx + i * (sub_w + gap), bot_y, sub_w, sub_h, t, s, fill=CHARCOAL_LIGHT, stroke=BRASS if i == 3 else SILVER_DARK, r=4, lw=0.9 if i == 3 else 0.8, title_size=7.4, sub_size=6.0)

        # Bottom row: Managed .NET CoreCLR & Platform
        _box(c, 18, 14, 150, 36, "OS / GPU / Drivers", "Windows 10/11 x64  |  OpenGL 3.3", fill=WHITE, stroke=SILVER_DARK, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=7.4, sub_size=6.0)
        _box(c, 182, 14, 280, 36, ".NET 8+ CoreCLR Hosting (Collectible ALC)", "Horizon.Runtime.dll  ->  Horizon.Core.dll  ->  Game *.Scripts.dll", fill=BRASS_SOFT, stroke=BRASS, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=7.4, sub_size=6.0)

        _arrow(c, 124, H - 54, 124, 158, BRASS, 1.2)
        _arrow(c, 356, H - 54, 356, 158, SILVER_DARK, 1.2)
        _bi_arrow(c, 92, 50, 92, 66, SILVER_DARK, 1.1)
        _bi_arrow(c, 388, 50, 388, 66, BRASS, 1.2)

    return DiagramFlowable(w, h, "Figure 3.1 — Horizon Engine v0.32.0 high-level native and managed architecture.", draw)


def diagram_game_loop(w=480):
    h = 112

    def draw(c, W, H):
        stages = [
            ("1. Poll Input", "GLFW events\n+ shortcuts"),
            ("2. Fixed Step", "PhysicsWorld\n1/60s dt"),
            ("3. Scripts", "Update / Events\n(Play Mode)"),
            ("4. Render", "Shadow + PBR\n+ FBO / Skybox"),
            ("5. Editor UI", "Dear ImGui\n(Editor Mode)"),
            ("6. Present", "SwapBuffers\n+ Profiler"),
        ]
        bw = 66
        bh = 48
        gap = 10
        start_x = 18
        y = 40
        for i, (t, s) in enumerate(stages):
            x = start_x + i * (bw + gap)
            _box(c, x, y, bw, bh, t, s, fill=CHARCOAL if i % 2 == 0 else GRAPHITE, stroke=BRASS if i in (1, 3) else SILVER_DARK, title_size=6.9, sub_size=5.8)
            if i < len(stages) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.1, head=4.0)
        # Loopback line
        c.setStrokeColor(BRASS)
        c.setLineWidth(1.1)
        lx = start_x + 5 * (bw + gap) + bw / 2
        rx = start_x + bw / 2
        c.line(lx, y, lx, 19)
        c.line(lx, 19, rx, 19)
        _arrow(c, rx, 19, rx, y - 1, BRASS, 1.1, head=4.5)
        c.setFillColor(TEXT_MUTED)
        c.setFont("HorizonSans", 6.5)
        c.drawCentredString(W / 2, 23, "Repeats every frame until window closes or ESC confirmed")

    return DiagramFlowable(w, h, "Figure 2.1 — Frame execution loop inside Engine::run().", draw)


def diagram_entity_component(w=480):
    h = 152

    def draw(c, W, H):
        _box(c, 18, 56, 94, 46, "World", "Owns entities\n+ tombstones", fill=GRAPHITE, stroke=BRASS, title_size=8.2, sub_size=6.2)
        _box(c, 140, 56, 118, 46, "GameObject", "uint64_t id (unique)\nname, tag, parentId", fill=CHARCOAL, stroke=BRASS, title_size=8.0, sub_size=6.2)
        _arrow(c, 112, 79, 139, 79, BRASS, 1.2)

        comps = [
            ("Transform", "position, rotation, scale"),
            ("Mesh + Material", "primitive/OBJ, PBR maps"),
            ("Light", "Directional or Point (<=8)"),
            ("PhysicsBody", "Box / Sphere / Capsule"),
            ("AudioSource", "clip, volume, pitch, loop"),
            ("ScriptComponent[]", "C# type + SerializeFields"),
        ]
        cw = 182
        ch = 18
        gap = 4.2
        cx = 282
        top_y = H - 28
        for i, (t, s) in enumerate(comps):
            yy = top_y - i * (ch + gap)
            c.setFillColor(WHITE)
            c.setStrokeColor(BRASS if i == 5 else BORDER_LIGHT)
            c.setLineWidth(0.9)
            c.roundRect(cx, yy, cw, ch, 3.5, stroke=1, fill=1)
            c.setFillColor(TEXT_DARK)
            c.setFont("HorizonSans-Bold", 6.8)
            c.drawString(cx + 7, yy + 6, t)
            c.setFillColor(TEXT_MUTED)
            c.setFont("HorizonSans", 6.1)
            c.drawRightString(cx + cw - 7, yy + 6, s)
            _arrow(c, 258, 79, cx - 1, yy + ch / 2, SILVER_DARK, 0.85, head=3.5)

    return DiagramFlowable(w, h, "Figure 9.1 — Horizon Engine World, GameObject, and fixed component composition.", draw)


def diagram_rendering_pipeline(w=480):
    h = 128

    def draw(c, W, H):
        steps = [
            ("1. Shadow Map", "Depth FBO\n1K / 2K PCF"),
            ("2. Opaque Pass", "Cook-Torrance\nGGX PBR"),
            ("3. Skybox", "Gradient +\nSun Disc"),
            ("4. Transparent", "Back-to-Front\nAlpha Blend"),
            ("5. Tone Map", "ACES + sRGB\n(+ Soft Glow)"),
            ("6. Target", "Viewport FBO\nor Backbuffer"),
        ]
        bw = 67
        bh = 52
        gap = 9
        sx = 16
        y = 50
        for i, (t, s) in enumerate(steps):
            x = sx + i * (bw + gap)
            _box(c, x, y, bw, bh, t, s, fill=GRAPHITE if i == 1 else CHARCOAL, stroke=BRASS if i in (0, 1, 4) else SILVER_DARK, title_size=6.7, sub_size=5.8)
            if i < len(steps) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.1, head=4.0)
        # Note bar for Low preset
        c.setFillColor(BRASS_SOFT)
        c.setStrokeColor(BRASS)
        c.setLineWidth(0.7)
        c.roundRect(16, 14, W - 32, 22, 4, stroke=1, fill=1)
        c.setFillColor(TEXT_DARK)
        c.setFont("HorizonSans-Bold", 6.5)
        c.drawString(24, 22, "Low Preset (Integrated GPU):")
        c.setFont("HorizonSans", 6.5)
        c.drawString(138, 22, "Skips Shadow Map, PBR lighting, Skybox & Soft Glow for maximum framerate on low-end hardware.")

    return DiagramFlowable(w, h, "Figure 13.1 — OpenGL 3.3 Core rendering pipeline across quality presets.", draw)


def diagram_scene_hierarchy(w=480):
    h = 136

    def draw(c, W, H):
        _box(c, 190, 96, 100, 26, "Scene Root (World)", "", fill=GRAPHITE, stroke=BRASS, title_size=7.4)
        nodes = [
            (20, 50, 82, 26, "GameManager", "No mesh | Script"),
            (110, 50, 82, 26, "SunLight", "Directional Light"),
            (200, 50, 82, 26, "ArenaFloor", "Static Cube"),
            (290, 50, 82, 26, "Player", "Dynamic + Script"),
            (380, 50, 82, 26, "Coin_1..N", "Trigger + Spin"),
        ]
        for x, y, bw, bh, t, s in nodes:
            _box(c, x, y, bw, bh, t, s, fill=CHARCOAL, stroke=SILVER_DARK, title_size=6.7, sub_size=5.6)
            _arrow(c, 240, 96, x + bw / 2, y + bh + 1, BRASS, 0.9, head=3.5)
        # Child attachment example under Player
        _box(c, 290, 12, 82, 24, "ChildMarker", "parentId = Player", fill=BRASS_SOFT, stroke=BRASS, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=6.5, sub_size=5.5)
        _arrow(c, 331, 50, 331, 37, BRASS, 1.0, head=3.5)
        c.setFillColor(TEXT_MUTED)
        c.setFont("HorizonSans", 6.2)
        c.drawString(18, 22, "Deleting a parent safely unparents children (parentId = 0) instead of crashing or losing objects.")

    return DiagramFlowable(w, h, "Figure 9.2 — Example SkyCollectorCS scene graph with parentId transform inheritance.", draw)


def diagram_asset_pipeline(w=480):
    h = 122

    def draw(c, W, H):
        stages = [
            ("assets/ Folder", "OBJ, BMP, TGA,\nPPM, WAV files"),
            ("PathResolver", "Normalize /\nBlock '..'"),
            ("AssetRegistry", "FNV-1a GUID\n.hreg manifest"),
            ("AssetManager", "Relative key\n& diagnostics"),
            ("CPU -> GPU", "TextureData gen\n+ Mesh VAO/VBO"),
        ]
        bw = 80
        bh = 52
        gap = 12
        sx = 16
        y = 48
        for i, (t, s) in enumerate(stages):
            x = sx + i * (bw + gap)
            _box(c, x, y, bw, bh, t, s, fill=CHARCOAL if i != 2 else GRAPHITE, stroke=BRASS if i in (1, 2, 4) else SILVER_DARK, title_size=7.0, sub_size=5.8)
            if i < len(stages) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.15, head=4.2)
        # Reimport note
        c.setFillColor(BRASS_SOFT)
        c.setStrokeColor(BRASS)
        c.setLineWidth(0.7)
        c.roundRect(16, 13, W - 32, 22, 4, stroke=1, fill=1)
        c.setFillColor(TEXT_DARK)
        c.setFont("HorizonSans", 6.4)
        c.drawCentredString(W / 2, 21, "Duplicate stems (terrain/stone.bmp vs buildings/stone.tga) stay distinct via canonical path keys and GUIDs. Reimport bumps generation.")

    return DiagramFlowable(w, h, "Figure 18.1 — Project-relative asset pipeline introduced in Horizon Engine v0.31.0 and retained in v0.32.0.", draw)


def diagram_scripting_abi(w=480):
    h = 136

    def draw(c, W, H):
        _box(c, 16, 48, 130, 56, "User C# Scripts", "GameBehaviour subclasses\n*.Scripts.dll (MemoryStream)\nNo unsafe pointers", fill=BRASS_SOFT, stroke=BRASS, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=7.6, sub_size=5.9)
        _box(c, 174, 48, 132, 56, "Horizon.Runtime.dll", "Collectible ALC (hot-reload)\nHorizon.Core.dll SDK\nException try/catch barrier", fill=CHARCOAL, stroke=BRASS, title_size=7.6, sub_size=5.9)
        _box(c, 334, 48, 130, 56, "Native C++20 Engine", "ScriptEngine + C-ABI v2\nScriptCallbackContext\nWorld::isEntityAlive()", fill=GRAPHITE, stroke=BRASS, title_size=7.6, sub_size=5.9)
        _bi_arrow(c, 146, 76, 174, 76, BRASS, 1.3)
        _bi_arrow(c, 306, 76, 334, 76, BRASS, 1.3)
        c.setFillColor(TEXT_MUTED)
        c.setFont("HorizonSans-Bold", 6.4)
        c.drawCentredString(160, 110, "Safe C#")
        c.drawCentredString(320, 110, "uint64_t IDs")
        c.setFont("HorizonSans", 6.4)
        c.drawCentredString(W / 2, 22, "Validate-Before-Unload: Reload loads candidate ALC first so failed reloads leave active scripts running.")

    return DiagramFlowable(w, h, "Figure 20.1 — Native-managed C# scripting boundary (CoreCLR hostfxr + C-ABI v2).", draw)


def diagram_dev_workflow(w=480):
    h = 96

    def draw(c, W, H):
        items = ["1. Create\n.hproj", "2. Build\nScene", "3. Import\nAssets", "4. PBR &\nPhysics", "5. Write\nC# Code", "6. Play\n(F5)", "7. Export\nPackage"]
        bw = 55
        bh = 44
        gap = 10
        sx = 17
        y = 28
        for i, lbl in enumerate(items):
            x = sx + i * (bw + gap)
            parts = lbl.split("\n")
            _box(c, x, y, bw, bh, parts[0], parts[1], fill=GRAPHITE if i == 6 else CHARCOAL, stroke=BRASS if i in (0, 5, 6) else SILVER_DARK, title_size=6.8, sub_size=5.8)
            if i < len(items) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.0, head=3.6)

    return DiagramFlowable(w, h, "Figure 22.1 — End-to-end game development workflow in Horizon Studio.", draw)


def diagram_export_pipeline(w=480):
    h = 118

    def draw(c, W, H):
        steps = [
            ("1. Validate", "Exe, scene,\nscript DLL"),
            ("2. Select Profile", "development/\nor release/"),
            ("3. Stage Copy", "Temp folder\n.staging-*"),
            ("4. Manifest", "export_manifest\n+ RunGame.bat"),
            ("5. Promote", "Verify & move\nto output dir"),
        ]
        bw = 80
        bh = 50
        gap = 12
        sx = 16
        y = 46
        for i, (t, s) in enumerate(steps):
            x = sx + i * (bw + gap)
            _box(c, x, y, bw, bh, t, s, fill=GRAPHITE if i == 4 else CHARCOAL, stroke=BRASS if i in (0, 2, 4) else SILVER_DARK, title_size=6.9, sub_size=5.8)
            if i < len(steps) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.15, head=4.0)
        c.setFillColor(TEXT_MUTED)
        c.setFont("HorizonSans", 6.4)
        c.drawCentredString(W / 2, 20, "On any error, the staging folder is deleted and the target output directory is never partially overwritten.")

    return DiagramFlowable(w, h, "Figure 24.1 — Atomic staged standalone export pipeline (BuildPipeline).", draw)


def diagram_transform_axes(w=480):
    h = 126

    def draw(c, W, H):
        ox, oy = 135, 42
        # Y axis (Up)
        _arrow(c, ox, oy, ox, oy + 62, colors.HexColor("#54A85B"), 2.0, head=6.0)
        c.setFillColor(colors.HexColor("#2E7D32"))
        c.setFont("HorizonSans-Bold", 7.8)
        c.drawString(ox + 6, oy + 58, "+Y (Up)")
        # X axis (Right)
        _arrow(c, ox, oy, ox + 72, oy, colors.HexColor("#D2524C"), 2.0, head=6.0)
        c.setFillColor(colors.HexColor("#B71C1C"))
        c.drawString(ox + 76, oy - 3, "+X (Right)")
        # -Z axis (Forward into screen)
        _arrow(c, ox, oy, ox + 36, oy + 32, colors.HexColor("#4B89DC"), 1.8, head=5.5, dashed=True)
        c.setFillColor(colors.HexColor("#2B5C9E"))
        c.drawString(ox + 40, oy + 30, "-Z (Forward)")
        # +Z axis (Toward viewer)
        _arrow(c, ox, oy, ox - 32, oy - 24, colors.HexColor("#4B89DC"), 2.0, head=6.0)
        c.drawString(ox - 92, oy - 27, "+Z (Toward Camera)")

        # Right side summary card
        _box(c, 255, 22, 205, 82, "Transform Order & Units",
             "Units: 1.0 unit = 1 meter (convention)\n"
             "Rotation: Euler degrees (X pitch, Y yaw, Z roll)\n"
             "Scale: Positive multipliers (default 1, 1, 1)\n"
             "Matrix: Translation * Rz * Ry * Rx * Scale\n"
             "Camera default: Looking toward -Z",
             fill=CHARCOAL, stroke=BRASS, title_size=7.8, sub_size=6.3)

    return DiagramFlowable(w, h, "Figure 12.1 — Horizon Engine right-handed 3D coordinate system and transform conventions.", draw)
