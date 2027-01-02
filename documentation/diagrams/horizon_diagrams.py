"""Original vector diagrams for Horizon Engine Official Handbook 2.0 (v0.39.2).

Drawn strictly with ReportLab vector primitives using the official Horizon Studio palette:
  Graphite #16171A | Dark Charcoal #1F2126 | Antique Brass #C59B4E | Warm Silver #C8C4BC

Font names are imported dynamically from build_handbook (with safe fallbacks so this
module never depends on hardcoded OS font paths).
"""

import math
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

# Default font keys; overridden cleanly by configure_fonts() from build_handbook.py
_F_SANS = "Helvetica"
_F_BOLD = "Helvetica-Bold"
_F_ITAL = "Helvetica-Oblique"


def configure_fonts(sans: str, bold: str, italic: str) -> None:
    global _F_SANS, _F_BOLD, _F_ITAL
    _F_SANS = sans
    _F_BOLD = bold
    _F_ITAL = italic


def _box(c, x, y, w, h, title, subtitle="", fill=CHARCOAL, stroke=BRASS,
         title_col=WHITE, sub_col=SILVER, r=4.5, lw=1.05, title_size=7.6, sub_size=6.1):
    c.setFillColor(fill)
    c.setStrokeColor(stroke)
    c.setLineWidth(lw)
    c.roundRect(x, y, w, h, r, stroke=1, fill=1)
    if subtitle:
        lines = subtitle.split("\n")
        total_sub_h = len(lines) * (sub_size + 1.5)
        title_y = y + h / 2 + total_sub_h / 2 - 2.0
        c.setFillColor(title_col)
        c.setFont(_F_BOLD, title_size)
        c.drawCentredString(x + w / 2, title_y, title)
        c.setFillColor(sub_col)
        c.setFont(_F_SANS, sub_size)
        sy = title_y - sub_size - 2.5
        for ln in lines:
            c.drawCentredString(x + w / 2, sy, ln)
            sy -= sub_size + 1.5
    else:
        c.setFillColor(title_col)
        c.setFont(_F_BOLD, title_size)
        c.drawCentredString(x + w / 2, y + h / 2 - title_size * 0.34, title)


def _arrow(c, x1, y1, x2, y2, color=BRASS, lw=1.2, head=4.6, dashed=False):
    c.saveState()
    c.setStrokeColor(color)
    c.setFillColor(color)
    c.setLineWidth(lw)
    if dashed:
        c.setDash(3, 2.2)
    c.line(x1, y1, x2, y2)
    c.setDash()
    ang = math.atan2(y2 - y1, x2 - x1)
    p = c.beginPath()
    p.moveTo(x2, y2)
    p.lineTo(x2 - head * math.cos(ang - 0.42), y2 - head * math.sin(ang - 0.42))
    p.lineTo(x2 - head * math.cos(ang + 0.42), y2 - head * math.sin(ang + 0.42))
    p.close()
    c.drawPath(p, stroke=0, fill=1)
    c.restoreState()


def _bi_arrow(c, x1, y1, x2, y2, color=BRASS, lw=1.15):
    _arrow(c, x1, y1, x2, y2, color=color, lw=lw, head=4.0)
    _arrow(c, x2, y2, x1, y1, color=color, lw=lw, head=4.0)


class DiagramFlowable(Flowable):
    def __init__(self, width, height, caption, draw_fn):
        super().__init__()
        self.width = width
        self.height = height
        self.caption = caption
        self._draw_fn = draw_fn
        self.spaceBefore = 7
        self.spaceAfter = 9

    def wrap(self, availWidth, availHeight):
        scale = min(1.0, availWidth / self.width) if self.width > availWidth else 1.0
        self._scale = scale
        cap_h = 15 if self.caption else 0
        return self.width * scale, self.height * scale + cap_h

    def draw(self):
        c = self.canv
        scale = getattr(self, "_scale", 1.0)
        cap_offset = 15 if self.caption else 0
        c.saveState()
        c.translate(0, cap_offset)
        c.scale(scale, scale)
        c.setFillColor(CARD_BG)
        c.setStrokeColor(BORDER_LIGHT)
        c.setLineWidth(0.8)
        c.roundRect(0, 0, self.width, self.height, 6, stroke=1, fill=1)
        self._draw_fn(c, self.width, self.height)
        c.restoreState()
        if self.caption:
            c.setFillColor(TEXT_MUTED)
            c.setFont(_F_ITAL, 7.6)
            c.drawCentredString((self.width * scale) / 2, 3.5, self.caption)


def diagram_architecture(w=492):
    h = 236

    def draw(c, W, H):
        _box(c, 16, H - 50, 224, 36, "Horizon Studio Editor", "Dear ImGui v1.91.9b  |  Gizmos  |  Undo/Redo  |  Profiler", fill=CHARCOAL, stroke=BRASS)
        _box(c, 252, H - 50, 224, 36, "Standalone Game Runtime", "--game <project.hproj>  |  --physics horizon|jolt", fill=CHARCOAL, stroke=SILVER)

        c.setFillColor(GRAPHITE)
        c.setStrokeColor(BRASS)
        c.setLineWidth(1.2)
        c.roundRect(16, 66, W - 32, 102, 6, stroke=1, fill=1)
        c.setFillColor(BRASS_LIGHT)
        c.setFont(_F_BOLD, 7.5)
        c.drawString(26, 154, "NATIVE C++20 ENGINE CORE  (Horizon.exe  —  v0.39.2)")

        sub_w = 104
        sub_h = 34
        gap = 8
        sx = 26
        top_row = [
            ("Renderer", "OpenGL 3.3 Core\nPBR / LOD / Instancing"),
            ("Scene & World", "GameObject + IDs\nHORIZON_SCENE 2"),
            ("Physics Backend", "Built-in AABB (def.)\nJolt v5.7.0 (ON)"),
            ("Audio Subsystem", "Built-in WaveOut/MF\nOpt. FMOD (OFF)"),
        ]
        bot_row = [
            ("Asset Pipeline", "Registry v2 / GUID\nOBJ / glTF / GLB / .hmat"),
            ("Anim, VFX & HUD", "VehicleRig / Lights\nSmoke / Analog HUD"),
            ("WorldGen & Maps", "Chunks / Biomes\nRoadNetwork / City"),
            ("ScriptEngine", "C-ABI v4 (hostfxr)\nPIMPL Isolation"),
        ]
        for i, (t, s) in enumerate(top_row):
            _box(c, sx + i * (sub_w + gap), 112, sub_w, sub_h, t, s, fill=CHARCOAL_LIGHT, stroke=BRASS if i in (0, 2) else SILVER_DARK, r=4, lw=0.85, title_size=7.0, sub_size=5.6)
        for i, (t, s) in enumerate(bot_row):
            _box(c, sx + i * (sub_w + gap), 74, sub_w, sub_h, t, s, fill=CHARCOAL_LIGHT, stroke=BRASS if i == 3 else SILVER_DARK, r=4, lw=0.9 if i == 3 else 0.8, title_size=7.0, sub_size=5.6)

        _box(c, 16, 14, 174, 36, "OS / GPU / Audio Drivers", "Windows 10/11 x64  |  OpenGL 3.3\nWinMM + Media Foundation", fill=WHITE, stroke=SILVER_DARK, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=7.1, sub_size=5.7)
        _box(c, 204, 14, 272, 36, ".NET 8+ CoreCLR Hosting (Collectible ALC)", "Horizon.Runtime.dll  →  Horizon.Core.dll  →  *.Scripts.dll", fill=BRASS_SOFT, stroke=BRASS, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=7.2, sub_size=5.9)

        _arrow(c, 128, H - 50, 128, 168, BRASS, 1.2)
        _arrow(c, 364, H - 50, 364, 168, SILVER_DARK, 1.2)
        _bi_arrow(c, 102, 50, 102, 66, SILVER_DARK, 1.1)
        _bi_arrow(c, 408, 50, 408, 66, BRASS, 1.2)

    return DiagramFlowable(w, h, "Figure 4.1 — Horizon Engine v0.39.2 native C++20 and managed .NET CoreCLR architecture.", draw)


def diagram_game_loop(w=492):
    h = 112

    def draw(c, W, H):
        stages = [
            ("1. Poll Input", "GLFW events\n+ focus guards"),
            ("2. Fixed Step", "Horizon or Jolt\n+ Vehicle 120Hz"),
            ("3. Scripts", "Update / Events\n(Play Mode)"),
            ("4. Render", "Cull + Shadow +\nPBR + Skybox"),
            ("5. Editor UI", "Dear ImGui\n(Editor Mode)"),
            ("6. Present", "SwapBuffers +\nGpuTimerRing"),
        ]
        bw, bh, gap, sx, y = 69, 48, 9, 16, 40
        for i, (t, s) in enumerate(stages):
            x = sx + i * (bw + gap)
            _box(c, x, y, bw, bh, t, s, fill=CHARCOAL if i % 2 == 0 else GRAPHITE, stroke=BRASS if i in (1, 3, 5) else SILVER_DARK, title_size=6.8, sub_size=5.6)
            if i < len(stages) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.1, head=4.0)
        lx = sx + 5 * (bw + gap) + bw / 2
        rx = sx + bw / 2
        c.setStrokeColor(BRASS)
        c.setLineWidth(1.05)
        c.line(lx, y, lx, 18)
        c.line(lx, 18, rx, 18)
        _arrow(c, rx, 18, rx, y - 1, BRASS, 1.05, head=4.3)
        c.setFillColor(TEXT_MUTED)
        c.setFont(_F_SANS, 6.4)
        c.drawCentredString(W / 2, 22, "Repeats every frame inside Engine::run(); ESC/Close triggers clean reverse-order shutdown")

    return DiagramFlowable(w, h, "Figure 4.2 — Frame execution loop inside Engine::run().", draw)


def diagram_entity_component(w=492):
    h = 158

    def draw(c, W, H):
        _box(c, 16, 56, 98, 48, "World", "Owns entities\n+ tombstone IDs\nisEntityAlive()", fill=GRAPHITE, stroke=BRASS, title_size=7.8, sub_size=5.8)
        _box(c, 142, 56, 118, 48, "GameObject", "uint64_t id (unique)\nname, tag, visible\nparentId hierarchy", fill=CHARCOAL, stroke=BRASS, title_size=7.6, sub_size=5.8)
        _arrow(c, 114, 80, 141, 80, BRASS, 1.2)

        comps = [
            ("Transform", "position, rotation, scale"),
            ("Mesh + Material", "OBJ/glTF/GLB, .hmat PBR"),
            ("Light", "Directional or Point (<=8)"),
            ("PhysicsBody", "Box / Sphere / Capsule"),
            ("AudioSource", "clip, volume, pitch, loop"),
            ("ScriptComponent[]", "C# class + [SerializeField]"),
        ]
        cw, ch, gap, cx, top_y = 200, 18.5, 4.4, 276, H - 28
        for i, (t, s) in enumerate(comps):
            yy = top_y - i * (ch + gap)
            c.setFillColor(WHITE)
            c.setStrokeColor(BRASS if i in (1, 5) else BORDER_LIGHT)
            c.setLineWidth(0.9)
            c.roundRect(cx, yy, cw, ch, 3.5, stroke=1, fill=1)
            c.setFillColor(TEXT_DARK)
            c.setFont(_F_BOLD, 6.7)
            c.drawString(cx + 7, yy + 6, t)
            c.setFillColor(TEXT_MUTED)
            c.setFont(_F_SANS, 5.9)
            c.drawRightString(cx + cw - 7, yy + 6, s)
            _arrow(c, 260, 80, cx - 1, yy + ch / 2, SILVER_DARK, 0.85, head=3.4)

    return DiagramFlowable(w, h, "Figure 5.1 — World, GameObject, tombstone ID safety, and component composition.", draw)


def diagram_scene_hierarchy(w=492):
    h = 138

    def draw(c, W, H):
        _box(c, 194, 98, 104, 26, "Scene Root (World)", "", fill=GRAPHITE, stroke=BRASS, title_size=7.3)
        nodes = [
            (16, 52, 86, 26, "GameManager", "No mesh | Script"),
            (110, 52, 86, 26, "SunLight", "Directional Light"),
            (204, 52, 86, 26, "ArenaFloor", "Static Collider"),
            (298, 52, 86, 26, "Player", "Dynamic + Script"),
            (392, 52, 84, 26, "Coin_1..N", "Trigger + Spin"),
        ]
        for x, y, bw, bh, t, s in nodes:
            _box(c, x, y, bw, bh, t, s, fill=CHARCOAL, stroke=SILVER_DARK, title_size=6.6, sub_size=5.5)
            _arrow(c, 246, 98, x + bw / 2, y + bh + 1, BRASS, 0.9, head=3.5)
        _box(c, 298, 12, 86, 24, "ChildMarker", "parentId = Player", fill=BRASS_SOFT, stroke=BRASS, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=6.5, sub_size=5.4)
        _arrow(c, 341, 52, 341, 37, BRASS, 1.0, head=3.5)
        c.setFillColor(TEXT_MUTED)
        c.setFont(_F_SANS, 6.2)
        c.drawString(16, 22, "Deleting a parent safely unparents children (parentId = 0); World::canReparent() prevents cycles.")

    return DiagramFlowable(w, h, "Figure 5.2 — Example SkyCollectorCS hierarchy illustrating parentId inheritance.", draw)


def diagram_asset_pipeline(w=492):
    h = 128

    def draw(c, W, H):
        stages = [
            ("assets/ Files", "OBJ, glTF, GLB\nPNG/JPG/HDR/WAV"),
            ("PathResolver", "Normalize '/'\nBlock '..'"),
            ("Registry v2", "FNV-1a GUID\nHash & Deps"),
            ("AssetManager", "Rename/Move\nGUID intact"),
            ("CPU → GPU", "stb/cgltf + gen\n.hmat slots"),
        ]
        bw, bh, gap, sx, y = 83, 52, 11, 16, 52
        for i, (t, s) in enumerate(stages):
            x = sx + i * (bw + gap)
            _box(c, x, y, bw, bh, t, s, fill=GRAPHITE if i == 2 else CHARCOAL, stroke=BRASS if i in (1, 2, 4) else SILVER_DARK, title_size=6.9, sub_size=5.6)
            if i < len(stages) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.15, head=4.0)
        c.setFillColor(BRASS_SOFT)
        c.setStrokeColor(BRASS)
        c.setLineWidth(0.7)
        c.roundRect(16, 13, W - 32, 24, 4, stroke=1, fill=1)
        c.setFillColor(TEXT_DARK)
        c.setFont(_F_SANS, 6.2)
        c.drawCentredString(W / 2, 22, "Atomic persistence writes temp file before replacing asset_registry.hreg (v2, reads legacy v1). Reimports bump TextureData::generation.")

    return DiagramFlowable(w, h, "Figure 6.1 — Asset Registry v2 workflow, path validation, and GPU cache invalidation.", draw)


def diagram_rendering_pipeline(w=492):
    h = 136

    def draw(c, W, H):
        steps = [
            ("1. Cull & LOD", "Frustum (6-pl)\nLODGroup [0..3]"),
            ("2. Shadow Pass", "Depth FBO 1K/2K\n3×3 PCF (snap)"),
            ("3. Opaque PBR", "GGX + dFdx/dFdy\n+ Instancing"),
            ("4. Sky & Fog", "Grad / .hdr Sky\nExp/Height Fog"),
            ("5. Transparent", "Alpha Blend\nBack-to-Front"),
            ("6. Output", "ACES + sRGB\n+ GpuTimerRing"),
        ]
        bw, bh, gap, sx, y = 69, 54, 9, 16, 54
        for i, (t, s) in enumerate(steps):
            x = sx + i * (bw + gap)
            _box(c, x, y, bw, bh, t, s, fill=GRAPHITE if i == 2 else CHARCOAL, stroke=BRASS if i in (1, 2, 5) else SILVER_DARK, title_size=6.6, sub_size=5.5)
            if i < len(steps) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.05, head=3.9)
        c.setFillColor(BRASS_SOFT)
        c.setStrokeColor(BRASS)
        c.setLineWidth(0.7)
        c.roundRect(16, 14, W - 32, 26, 4, stroke=1, fill=1)
        c.setFillColor(TEXT_DARK)
        c.setFont(_F_BOLD, 6.2)
        c.drawString(24, 24.5, "Honest Core Scope:")
        c.setFont(_F_SANS, 6.1)
        c.drawString(96, 24.5, "Forward OpenGL 3.3 Core (max 8 point lights, droppedPointLights tracked). Soft Glow = single-pass lift (not Gaussian bloom).")

    return DiagramFlowable(w, h, "Figure 7.1 — OpenGL 3.3 Core forward PBR rendering pipeline (including v0.38.0 culling, LOD & instancing).", draw)


def diagram_physics_backend(w=492):
    h = 162

    def draw(c, W, H):
        _box(c, 16, 68, 120, 50, "CLI / Launch Config", "--physics horizon | jolt\nDefault runtime: horizon\nHORIZON_ENABLE_JOLT=ON", fill=GRAPHITE, stroke=BRASS, title_size=7.0, sub_size=5.6)
        _box(c, 166, 68, 118, 50, "Dispatch Layer", "PhysicsBackendType\nScriptEngine (PIMPL)\nZero Jolt in C# ABI", fill=CHARCOAL, stroke=BRASS, title_size=7.0, sub_size=5.6)
        _box(c, 316, 94, 160, 48, "Built-in PhysicsWorld", "Spatial-hash grid + AABB\nSphere / Capsule rays\nVehiclePhysics (120 Hz)", fill=WHITE, stroke=SILVER_DARK, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=7.0, sub_size=5.5)
        _box(c, 316, 34, 160, 48, "Jolt Physics v5.7.0", "OBB / Mesh / Rigid bodies\nWheeledVehicleController\nMulti-surface traction", fill=BRASS_SOFT, stroke=BRASS, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=7.0, sub_size=5.5)
        _arrow(c, 136, 93, 165, 93, BRASS, 1.2)
        _arrow(c, 284, 100, 315, 118, SILVER_DARK, 1.15)
        _arrow(c, 284, 85, 315, 58, BRASS, 1.25)
        c.setFillColor(TEXT_MUTED)
        c.setFont(_F_SANS, 6.1)
        c.drawCentredString(W / 2, 13, "C# scripts always consume stable POD structs (VehicleTelemetryData / WheelTelemetryData) regardless of active backend.")

    return DiagramFlowable(w, h, "Figure 8.1 — Physics backend selection and PIMPL isolation between built-in PhysicsWorld and Jolt v5.7.0.", draw)


def diagram_audio_architecture(w=492):
    h = 162

    def draw(c, W, H):
        _box(c, 16, 68, 116, 50, "Callers & Game", "Audio.Play() (C#)\nAudioSource comps\nVehicleAudioController", fill=GRAPHITE, stroke=BRASS, title_size=7.0, sub_size=5.6)
        _box(c, 160, 68, 122, 50, "IAudioBackend", "AudioBackendFactory\nallowFallback=false\nEvent diagnostics", fill=CHARCOAL, stroke=BRASS, title_size=7.1, sub_size=5.6)
        _box(c, 314, 94, 162, 48, "BuiltInAudioBackend", "32-voice 44.1 kHz WaveOut\nWAV + Win32 Media Found.\nSFX / Music / UI + 3D pan", fill=WHITE, stroke=BRASS, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=6.9, sub_size=5.5)
        _box(c, 314, 34, 162, 48, "FmodAudioBackend (Opt.)", "HORIZON_ENABLE_FMOD=OFF\nLocal SDK only (not bundled)\nReal vs. virtual voice audit", fill=BRASS_SOFT, stroke=SILVER_DARK, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=6.9, sub_size=5.5)
        _arrow(c, 132, 93, 159, 93, BRASS, 1.2)
        _arrow(c, 282, 100, 313, 118, BRASS, 1.2)
        _arrow(c, 282, 85, 313, 58, SILVER_DARK, 1.05, dashed=True)
        c.setFillColor(TEXT_MUTED)
        c.setFont(_F_SANS, 6.0)
        c.drawCentredString(W / 2, 13, "Built-in clips: click, jump, coin, hit, win, lose. Files: .wav + Win32 (.mp3, .m4a, .aac, .wma, .flac); .ogg not supported.")

    return DiagramFlowable(w, h, "Figure 9.1 — Hybrid IAudioBackend architecture: default WaveOut/Media Foundation mixer vs. optional FMOD Studio.", draw)


def diagram_scripting_abi(w=492):
    h = 138

    def draw(c, W, H):
        _box(c, 16, 50, 136, 56, "User C# Scripts", "GameBehaviour subclasses\n*.Scripts.dll (MemoryStream)\nNo unsafe pointers", fill=BRASS_SOFT, stroke=BRASS, title_col=TEXT_DARK, sub_col=TEXT_MUTED, title_size=7.4, sub_size=5.8)
        _box(c, 178, 50, 136, 56, "Horizon.Runtime.dll", "Collectible ALC (hot-reload)\nHorizon.Core.dll SDK\ntry/catch barrier", fill=CHARCOAL, stroke=BRASS, title_size=7.4, sub_size=5.8)
        _box(c, 340, 50, 136, 56, "Native C++20 Engine", "ScriptEngine + C-ABI v4\nstatic_assert layout checks\nWorld::isEntityAlive()", fill=GRAPHITE, stroke=BRASS, title_size=7.4, sub_size=5.8)
        _bi_arrow(c, 152, 78, 178, 78, BRASS, 1.3)
        _bi_arrow(c, 314, 78, 340, 78, BRASS, 1.3)
        c.setFillColor(TEXT_MUTED)
        c.setFont(_F_BOLD, 6.3)
        c.drawCentredString(165, 112, "Safe C#")
        c.drawCentredString(327, 112, "uint64_t IDs")
        c.setFont(_F_SANS, 6.2)
        c.drawCentredString(W / 2, 22, "Validate-Before-Unload: candidate ALC loads & validates before unloading the previous context. CoreCLR stays alive per process.")

    return DiagramFlowable(w, h, "Figure 11.1 — Managed/native boundary via .NET 8+ CoreCLR (hostfxr) and stable C-ABI v4.", draw)


def diagram_worldgen_pipeline(w=492):
    h = 132

    def draw(c, W, H):
        steps = [
            ("WorldGenConfig", "Seed, BiomeType\nChunkCoord"),
            ("NoiseAndBiomes", "Multi-octave\nheight & biome"),
            ("RoadNetwork", "Connected graph\n& clearance"),
            ("ChunkGenerator", "Terrain, roads\n& prop instances"),
            ("WorldManager", "Stream/unload +\nJolt & Instancing"),
        ]
        bw, bh, gap, sx, y = 83, 52, 11, 16, 54
        for i, (t, s) in enumerate(steps):
            x = sx + i * (bw + gap)
            _box(c, x, y, bw, bh, t, s, fill=GRAPHITE if i == 4 else CHARCOAL, stroke=BRASS if i in (0, 3, 4) else SILVER_DARK, title_size=6.7, sub_size=5.5)
            if i < len(steps) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.1, head=4.0)
        c.setFillColor(BRASS_SOFT)
        c.setStrokeColor(BRASS)
        c.setLineWidth(0.7)
        c.roundRect(16, 13, W - 32, 24, 4, stroke=1, fill=1)
        c.setFillColor(TEXT_DARK)
        c.setFont(_F_SANS, 6.1)
        c.drawCentredString(W / 2, 22, "Status: C++ library modules verified by ProceduralWorldTest & MapRegistryAndCityTest (not yet an Editor authoring tab).")

    return DiagramFlowable(w, h, "Figure 13.1 — Deterministic procedural world-generation and chunk-streaming pipeline (include/horizon/WorldGen/).", draw)


def diagram_export_pipeline(w=492):
    h = 120

    def draw(c, W, H):
        steps = [
            ("1. Validate", "Exe, scene,\nscript DLL"),
            ("2. Profile", "development/\nor release/"),
            ("3. Stage Copy", "Temp folder\n.staging-*"),
            ("4. Manifest", "export_manifest\n+ RunGame.bat"),
            ("5. Promote", "Verify & move\nto output dir"),
        ]
        bw, bh, gap, sx, y = 83, 50, 11, 16, 46
        for i, (t, s) in enumerate(steps):
            x = sx + i * (bw + gap)
            _box(c, x, y, bw, bh, t, s, fill=GRAPHITE if i == 4 else CHARCOAL, stroke=BRASS if i in (0, 2, 4) else SILVER_DARK, title_size=6.8, sub_size=5.6)
            if i < len(steps) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.15, head=4.0)
        c.setFillColor(TEXT_MUTED)
        c.setFont(_F_SANS, 6.2)
        c.drawCentredString(W / 2, 19, "Any validation or copy error removes the staging directory cleanly and preserves existing output files.")

    return DiagramFlowable(w, h, "Figure 16.1 — Atomic staged standalone export pipeline (BuildPipeline).", draw)


def diagram_transform_axes(w=492):
    h = 126

    def draw(c, W, H):
        ox, oy = 138, 42
        _arrow(c, ox, oy, ox, oy + 62, colors.HexColor("#54A85B"), 2.0, head=6.0)
        c.setFillColor(colors.HexColor("#2E7D32"))
        c.setFont(_F_BOLD, 7.6)
        c.drawString(ox + 6, oy + 58, "+Y (Up)")
        _arrow(c, ox, oy, ox + 72, oy, colors.HexColor("#D2524C"), 2.0, head=6.0)
        c.setFillColor(colors.HexColor("#B71C1C"))
        c.drawString(ox + 76, oy - 3, "+X (Right)")
        _arrow(c, ox, oy, ox + 36, oy + 32, colors.HexColor("#4B89DC"), 1.8, head=5.5, dashed=True)
        c.setFillColor(colors.HexColor("#2B5C9E"))
        c.drawString(ox + 40, oy + 30, "-Z (Forward)")
        _arrow(c, ox, oy, ox - 32, oy - 24, colors.HexColor("#4B89DC"), 2.0, head=6.0)
        c.drawString(ox - 96, oy - 27, "+Z (Toward Camera)")

        _box(c, 260, 22, 214, 82, "Transform Order & Units",
             "Units: 1.0 unit = 1 meter (convention)\n"
             "Rotation: Euler degrees (X pitch, Y yaw, Z roll)\n"
             "Scale: Positive multipliers (default 1, 1, 1)\n"
             "Matrix: Translation * Rz * Ry * Rx * Scale\n"
             "Camera default: Looking toward -Z",
             fill=CHARCOAL, stroke=BRASS, title_size=7.6, sub_size=6.1)

    return DiagramFlowable(w, h, "Figure 5.3 — Horizon Engine right-handed 3D coordinate system and transform conventions.", draw)


def diagram_dev_workflow(w=492):
    h = 96

    def draw(c, W, H):
        items = ["1. Create\n.hproj", "2. Build\nScene", "3. Import\nAssets", "4. PBR &\nPhysics", "5. Write\nC# Code", "6. Play\n(F5)", "7. Export\nPackage"]
        bw, bh, gap, sx, y = 57, 44, 9.8, 16, 28
        for i, lbl in enumerate(items):
            x = sx + i * (bw + gap)
            parts = lbl.split("\n")
            _box(c, x, y, bw, bh, parts[0], parts[1], fill=GRAPHITE if i == 6 else CHARCOAL, stroke=BRASS if i in (0, 5, 6) else SILVER_DARK, title_size=6.6, sub_size=5.6)
            if i < len(items) - 1:
                _arrow(c, x + bw + 1, y + bh / 2, x + bw + gap - 1, y + bh / 2, BRASS, 1.0, head=3.5)

    return DiagramFlowable(w, h, "Figure 2.1 — End-to-end game development workflow in Horizon Studio.", draw)
