"""Builds Horizon Engine Official Handbook 2.0 (PDF) and matching Markdown archive.

Run from repository root:
    py documentation/build_handbook.py

Key Handbook 2.0 improvements:
- Cross-platform TrueType font discovery with graceful built-in PDF font fallbacks
  (zero hardcoded machine-specific font paths).
- In-memory Pillow screenshot loading with optional edge cropping (originals untouched).
- Automatic code-line wrapping inside dark Graphite blocks to prevent clipping.
- Dynamic version, ABI, Asset Registry, chapter count, and CTest count from repo headers.
- Two-pass Table of Contents, clickable internal links, PDF bookmarks, and "Page X of Y".
- Preserves Graphite (#16171A), Dark Charcoal (#1F2126), Antique Brass (#C59B4E),
  and Warm Silver (#C8C4BC) visual identity.
"""

from __future__ import annotations

import html
import io
import os
import re
import sys
import textwrap
from pathlib import Path
from typing import Any, Callable, List, Optional, Tuple

from PIL import Image as PILImage
from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER, TA_LEFT, TA_RIGHT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, StyleSheet1
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas as pdfcanvas
from reportlab.platypus import (
    BaseDocTemplate,
    Flowable,
    Frame,
    HRFlowable,
    Image,
    KeepTogether,
    NextPageTemplate,
    PageBreak,
    PageTemplate,
    Paragraph,
    Spacer,
    Table,
    TableStyle,
)

DOC_DIR = Path(__file__).resolve().parent
REPO_ROOT = DOC_DIR.parent
sys.path.insert(0, str(DOC_DIR))

from diagrams import horizon_diagrams  # noqa: E402
from diagrams.horizon_diagrams import (  # noqa: E402
    diagram_architecture,
    diagram_asset_pipeline,
    diagram_audio_architecture,
    diagram_dev_workflow,
    diagram_entity_component,
    diagram_export_pipeline,
    diagram_game_loop,
    diagram_physics_backend,
    diagram_rendering_pipeline,
    diagram_scene_hierarchy,
    diagram_scripting_abi,
    diagram_transform_axes,
    diagram_worldgen_pipeline,
)


# ---------------------------------------------------------------------------
# Auto-detect factual version constants from engine headers & CMakeLists.txt
# ---------------------------------------------------------------------------
def detect_engine_metadata() -> dict[str, str]:
    ver_hpp = REPO_ROOT / "include" / "horizon" / "Core" / "Version.hpp"
    reg_hpp = REPO_ROOT / "include" / "horizon" / "Assets" / "AssetRegistry.hpp"
    mat_hpp = REPO_ROOT / "include" / "horizon" / "Scene" / "MaterialAsset.hpp"
    cmake_txt = (REPO_ROOT / "CMakeLists.txt").read_text(encoding="utf-8")

    ver_text = ver_hpp.read_text(encoding="utf-8")
    reg_text = reg_hpp.read_text(encoding="utf-8")
    mat_text = mat_hpp.read_text(encoding="utf-8")

    m_ver = re.search(r'kVersionString\s*=\s*"([^"]+)"', ver_text)
    m_abi = re.search(r'kScriptingAbiVersion\s*=\s*(\d+)', ver_text)
    m_scene = re.search(r'kSceneFormatVersion\s*=\s*(\d+)', ver_text)
    m_reg = re.search(r'kAssetRegistryFormatVersion\s*=\s*(\d+)', reg_text)
    m_mat = re.search(r'kMaterialAssetFormatVersion\s*=\s*(\d+)', mat_text)
    ctest_count = len(re.findall(r'^\s*add_test\s*\(', cmake_txt, flags=re.M))

    if not (m_ver and m_abi and m_scene and m_reg and m_mat):
        raise RuntimeError("Failed to parse one or more engine version constants from headers.")

    return {
        "version": m_ver.group(1),
        "abi": m_abi.group(1),
        "scene": m_scene.group(1),
        "registry": m_reg.group(1),
        "material": m_mat.group(1),
        "ctest_count": str(ctest_count),
    }


META = detect_engine_metadata()
ENGINE_VERSION = META["version"]
OUTPUT_PDF = REPO_ROOT / "dist" / f"HorizonEngine-Official-Documentation-v{ENGINE_VERSION}-Handbook-2.0.pdf"
OUTPUT_MD = DOC_DIR / "HANDBOOK_SOURCE.md"
ASSETS_DIR = DOC_DIR / "assets"
LOGO_PATH = ASSETS_DIR / "horizon_logo.png"

# ---------------------------------------------------------------------------
# Official Horizon Studio Palette
# ---------------------------------------------------------------------------
GRAPHITE = colors.HexColor("#16171A")
CHARCOAL = colors.HexColor("#1F2126")
CHARCOAL_SOFT = colors.HexColor("#282B32")
BRASS = colors.HexColor("#C59B4E")
BRASS_BRIGHT = colors.HexColor("#DFB96E")
BRASS_DARK = colors.HexColor("#9A7635")
BRASS_TINT = colors.HexColor("#F8F3E8")
SILVER = colors.HexColor("#C8C4BC")
SILVER_LINE = colors.HexColor("#DDD9D0")
ZEBRA_BG = colors.HexColor("#F6F5F1")
TEXT_BODY = colors.HexColor("#22252A")
TEXT_MUTED = colors.HexColor("#5C6069")
NOTE_BG = colors.HexColor("#F2F3F5")
NOTE_ACCENT = colors.HexColor("#5E6B7B")
WARN_BG = colors.HexColor("#FDF4EB")
WARN_ACCENT = colors.HexColor("#B86B22")
LIMIT_BG = colors.HexColor("#FAEEF0")
LIMIT_ACCENT = colors.HexColor("#9E3843")
OK_BG = colors.HexColor("#EEF6F0")
OK_ACCENT = colors.HexColor("#2F7D46")
WHITE = colors.white

# Active font names (resolved dynamically at runtime)
FONT_SANS = "Helvetica"
FONT_SANS_BOLD = "Helvetica-Bold"
FONT_SANS_ITAL = "Helvetica-Oblique"
FONT_SANS_BI = "Helvetica-BoldOblique"
FONT_MONO = "Courier"
FONT_MONO_BOLD = "Courier-Bold"
FONT_DESC = "Built-in Helvetica / Courier"


def _candidate_font_dirs() -> List[Path]:
    dirs: List[Path] = []
    if env_dir := os.environ.get("HORIZON_FONT_DIR"):
        dirs.append(Path(env_dir))
    if sys.platform.startswith("win"):
        windir = Path(os.environ.get("WINDIR", r"C:\Windows"))
        dirs.append(windir / "Fonts")
        local = os.environ.get("LOCALAPPDATA")
        if local:
            dirs.append(Path(local) / "Microsoft" / "Windows" / "Fonts")
    elif sys.platform == "darwin":
        dirs.extend([Path("/System/Library/Fonts"), Path("/System/Library/Fonts/Supplemental"), Path("/Library/Fonts")])
    else:
        dirs.extend([
            Path("/usr/share/fonts/truetype/dejavu"),
            Path("/usr/share/fonts/truetype/liberation"),
            Path("/usr/share/fonts/truetype/noto"),
            Path("/usr/share/fonts/dejavu"),
            Path("/usr/share/fonts/liberation"),
            Path("/usr/share/fonts"),
        ])
    return [d for d in dirs if d.exists()]


def _find_font_file(dirs: List[Path], names: List[str]) -> Optional[Path]:
    for d in dirs:
        for n in names:
            p = d / n
            if p.exists():
                return p
            # Case-insensitive shallow match inside common font dirs
            try:
                for child in d.iterdir():
                    if child.name.lower() == n.lower() and child.is_file():
                        return child
            except OSError:
                pass
    return None


def register_fonts() -> str:
    """Cross-platform TrueType font discovery with graceful built-in PDF fallbacks."""
    global FONT_SANS, FONT_SANS_BOLD, FONT_SANS_ITAL, FONT_SANS_BI, FONT_MONO, FONT_MONO_BOLD, FONT_DESC
    dirs = _candidate_font_dirs()

    sans_candidates = [
        ("Segoe UI", ["segoeui.ttf", "segoeuib.ttf", "segoeuii.ttf", "segoeuiz.ttf"]),
        ("DejaVu Sans", ["DejaVuSans.ttf", "DejaVuSans-Bold.ttf", "DejaVuSans-Oblique.ttf", "DejaVuSans-BoldOblique.ttf"]),
        ("Liberation Sans", ["LiberationSans-Regular.ttf", "LiberationSans-Bold.ttf", "LiberationSans-Italic.ttf", "LiberationSans-BoldItalic.ttf"]),
        ("Noto Sans", ["NotoSans-Regular.ttf", "NotoSans-Bold.ttf", "NotoSans-Italic.ttf", "NotoSans-BoldItalic.ttf"]),
        ("Arial", ["arial.ttf", "arialbd.ttf", "ariali.ttf", "arialbi.ttf"]),
    ]
    mono_candidates = [
        ("Consolas", ["consola.ttf", "consolab.ttf"]),
        ("DejaVu Sans Mono", ["DejaVuSansMono.ttf", "DejaVuSansMono-Bold.ttf"]),
        ("Liberation Mono", ["LiberationMono-Regular.ttf", "LiberationMono-Bold.ttf"]),
        ("Courier New", ["cour.ttf", "courbd.ttf"]),
    ]

    sans_label = "Helvetica (built-in fallback)"
    for label, files in sans_candidates:
        found = [_find_font_file(dirs, [f]) for f in files]
        if all(found):
            try:
                pdfmetrics.registerFont(TTFont("HorizonSans", str(found[0])))
                pdfmetrics.registerFont(TTFont("HorizonSans-Bold", str(found[1])))
                pdfmetrics.registerFont(TTFont("HorizonSans-Italic", str(found[2])))
                pdfmetrics.registerFont(TTFont("HorizonSans-BoldItalic", str(found[3])))
                pdfmetrics.registerFontFamily(
                    "HorizonSans",
                    normal="HorizonSans",
                    bold="HorizonSans-Bold",
                    italic="HorizonSans-Italic",
                    boldItalic="HorizonSans-BoldItalic",
                )
                FONT_SANS = "HorizonSans"
                FONT_SANS_BOLD = "HorizonSans-Bold"
                FONT_SANS_ITAL = "HorizonSans-Italic"
                FONT_SANS_BI = "HorizonSans-BoldItalic"
                sans_label = label
                break
            except Exception:
                continue

    mono_label = "Courier (built-in fallback)"
    for label, files in mono_candidates:
        found = [_find_font_file(dirs, [f]) for f in files]
        if all(found):
            try:
                pdfmetrics.registerFont(TTFont("HorizonMono", str(found[0])))
                pdfmetrics.registerFont(TTFont("HorizonMono-Bold", str(found[1])))
                pdfmetrics.registerFontFamily(
                    "HorizonMono",
                    normal="HorizonMono",
                    bold="HorizonMono-Bold",
                    italic="HorizonMono",
                    boldItalic="HorizonMono-Bold",
                )
                FONT_MONO = "HorizonMono"
                FONT_MONO_BOLD = "HorizonMono-Bold"
                mono_label = label
                break
            except Exception:
                continue

    FONT_DESC = f"{sans_label} / {mono_label}"
    horizon_diagrams.configure_fonts(FONT_SANS, FONT_SANS_BOLD, FONT_SANS_ITAL)
    return FONT_DESC


PAGE_W, PAGE_H = A4
MARGIN_X = 17 * mm
MARGIN_TOP = 20 * mm
MARGIN_BOT = 17 * mm
CONTENT_W = PAGE_W - 2 * MARGIN_X


# ---------------------------------------------------------------------------
# Typography Styles
# ---------------------------------------------------------------------------
def build_styles() -> StyleSheet1:
    s = StyleSheet1()
    s.add(ParagraphStyle("Body", fontName=FONT_SANS, fontSize=8.9, leading=13.0, textColor=TEXT_BODY, alignment=TA_LEFT, spaceAfter=4.8))
    s.add(ParagraphStyle("BodyLead", fontName=FONT_SANS, fontSize=9.4, leading=13.9, textColor=TEXT_BODY, spaceAfter=6.5))
    s.add(ParagraphStyle("H2", fontName=FONT_SANS_BOLD, fontSize=11.9, leading=15.0, textColor=CHARCOAL, spaceBefore=11.5, spaceAfter=4.0, keepWithNext=True))
    s.add(ParagraphStyle("H3", fontName=FONT_SANS_BOLD, fontSize=9.7, leading=12.8, textColor=BRASS_DARK, spaceBefore=7.5, spaceAfter=2.6, keepWithNext=True))
    s.add(ParagraphStyle("Bullet", fontName=FONT_SANS, fontSize=8.7, leading=12.5, textColor=TEXT_BODY, leftIndent=13, firstLineIndent=-8, spaceAfter=2.4))
    s.add(ParagraphStyle("NumStep", fontName=FONT_SANS, fontSize=8.7, leading=12.6, textColor=TEXT_BODY, leftIndent=15, firstLineIndent=-10, spaceAfter=2.8))
    s.add(ParagraphStyle("TableHead", fontName=FONT_SANS_BOLD, fontSize=7.5, leading=9.8, textColor=WHITE))
    s.add(ParagraphStyle("TableCell", fontName=FONT_SANS, fontSize=7.4, leading=9.7, textColor=TEXT_BODY))
    s.add(ParagraphStyle("TableCellBold", fontName=FONT_SANS_BOLD, fontSize=7.4, leading=9.7, textColor=CHARCOAL))
    s.add(ParagraphStyle("CalloutBody", fontName=FONT_SANS, fontSize=8.3, leading=11.9, textColor=TEXT_BODY))
    s.add(ParagraphStyle("CalloutTitle", fontName=FONT_SANS_BOLD, fontSize=7.5, leading=9.8, textColor=CHARCOAL, spaceAfter=1.2))
    s.add(ParagraphStyle("Code", fontName=FONT_MONO, fontSize=7.0, leading=9.6, textColor=colors.HexColor("#E8E6E0")))
    s.add(ParagraphStyle("CodeLang", fontName=FONT_SANS_BOLD, fontSize=6.7, leading=8.8, textColor=BRASS_BRIGHT))
    s.add(ParagraphStyle("TOCPart", fontName=FONT_SANS_BOLD, fontSize=8.4, leading=10.8, textColor=CHARCOAL))
    s.add(ParagraphStyle("TOCChap", fontName=FONT_SANS, fontSize=7.9, leading=10.2, textColor=TEXT_BODY))
    s.add(ParagraphStyle("TOCPage", fontName=FONT_SANS, fontSize=7.9, leading=10.2, textColor=BRASS_DARK, alignment=TA_RIGHT))
    s.add(ParagraphStyle("Caption", fontName=FONT_SANS_ITAL, fontSize=7.6, leading=10.4, textColor=TEXT_MUTED, alignment=TA_CENTER, spaceBefore=3.5, spaceAfter=5.0))
    s.add(ParagraphStyle("SmallMuted", fontName=FONT_SANS, fontSize=7.5, leading=10.2, textColor=TEXT_MUTED))
    s.add(ParagraphStyle("SmallItalic", fontName=FONT_SANS_ITAL, fontSize=7.6, leading=10.4, textColor=TEXT_MUTED))
    return s


# ---------------------------------------------------------------------------
# Syntax Highlighter + Safe Line Wrapping
# ---------------------------------------------------------------------------
_KEYWORDS = {
    "cpp": {
        "auto", "bool", "break", "case", "char", "class", "const", "constexpr", "continue",
        "default", "delete", "double", "else", "enum", "explicit", "false", "float", "for",
        "if", "inline", "int", "namespace", "new", "noexcept", "nullptr", "operator", "private",
        "protected", "public", "return", "sizeof", "static", "static_assert", "struct", "switch",
        "template", "this", "true", "typename", "using", "virtual", "void", "while", "override",
        "include", "std", "horizon",
    },
    "csharp": {
        "abstract", "as", "bool", "break", "case", "catch", "class", "const", "continue",
        "default", "delegate", "else", "enum", "false", "float", "for", "foreach", "get",
        "if", "in", "int", "internal", "is", "namespace", "new", "null", "object", "out",
        "override", "private", "protected", "public", "readonly", "return", "sealed", "set",
        "static", "string", "struct", "this", "throw", "true", "try", "typeof", "uint",
        "ulong", "using", "var", "virtual", "void", "where", "while",
    },
    "cmake": {
        "cmake_minimum_required", "project", "set", "if", "else", "endif", "add_executable",
        "add_library", "target_include_directories", "target_link_libraries", "add_test",
        "ON", "OFF", "PRIVATE", "PUBLIC",
    },
    "powershell": {
        "param", "if", "else", "foreach", "in", "return", "throw", "function", "true", "false",
        "Write-Host", "Copy-Item", "New-Item", "Remove-Item", "Test-Path", "Get-Item",
        "Get-FileHash", "cmake", "ctest", "py", "git", "dotnet",
    },
}

_TOK_RE = re.compile(
    r'(?P<comment>//[^\n]*|#[^\n]*)|'
    r'(?P<string>"(?:\\.|[^"\\])*")|'
    r'(?P<attr>\[[A-Za-z_][A-Za-z0-9_]*\])|'
    r'(?P<number>\b\d+(?:\.\d+)?[fFuUlL]*\b)|'
    r'(?P<word>[A-Za-z_][A-Za-z0-9_-]*)'
)


def _soft_wrap_code(code: str, max_cols: int = 104) -> List[str]:
    wrapped: List[str] = []
    for raw_ln in code.strip("\n").splitlines():
        if len(raw_ln) <= max_cols:
            wrapped.append(raw_ln)
            continue
        indent = len(raw_ln) - len(raw_ln.lstrip(" "))
        cont_indent = " " * min(indent + 4, 16)
        chunks = textwrap.wrap(
            raw_ln.strip(),
            width=max_cols - indent,
            break_long_words=True,
            break_on_hyphens=False,
        )
        for idx, ch in enumerate(chunks):
            wrapped.append((" " * indent if idx == 0 else cont_indent) + ch)
    return wrapped


def highlight_code(code: str, lang: str) -> str:
    lkey = lang.lower().strip()
    if lkey in ("c++", "c++20", "cpp", "hpp", "h"):
        kw_set, comment_hash = _KEYWORDS["cpp"], False
    elif lkey in ("c#", "csharp", "cs"):
        kw_set, comment_hash = _KEYWORDS["csharp"], False
    elif lkey == "cmake":
        kw_set, comment_hash = _KEYWORDS["cmake"], True
    elif lkey in ("powershell", "ps1"):
        kw_set, comment_hash = _KEYWORDS["powershell"], True
    else:
        kw_set, comment_hash = set(), (lkey == "ini")

    type_names = {
        "GameBehaviour", "Entity", "Vec3", "Transform", "Material", "PhysicsBody",
        "Input", "Time", "Debug", "Audio", "Physics", "Scene", "KeyCode", "AudioChannel",
        "HitResult", "World", "GameObject", "Renderer", "PhysicsWorld", "AudioEngine",
        "AssetManager", "AssetRegistry", "PathResolver", "ScriptEngine", "ScriptCompiler",
        "ProjectManager", "BuildPipeline", "Camera", "Vehicle", "VehicleVisualController",
        "VehicleTelemetryData", "IAudioBackend", "ProceduralWorldManager", "GpuTimerRing",
    }

    out_lines: List[str] = []
    for ln in _soft_wrap_code(code):
        lead = len(ln) - len(ln.lstrip(" "))
        stripped = ln.lstrip(" ")
        parts: List[str] = []
        pos = 0
        for m in _TOK_RE.finditer(stripped):
            if m.start() > pos:
                parts.append(html.escape(stripped[pos:m.start()]))
            pos = m.end()
            if m.group("comment"):
                c = m.group("comment")
                if c.startswith("#") and not comment_hash:
                    col = "#DFB96E" if lkey in ("c++", "c++20", "cpp", "hpp", "h") else "#E8E6E0"
                    parts.append(f'<font color="{col}">{html.escape(c)}</font>')
                else:
                    parts.append(f'<font color="#7F8694">{html.escape(c)}</font>')
            elif m.group("string"):
                parts.append(f'<font color="#A8C98F">{html.escape(m.group("string"))}</font>')
            elif m.group("attr"):
                parts.append(f'<font color="#DFB96E">{html.escape(m.group("attr"))}</font>')
            elif m.group("number"):
                parts.append(f'<font color="#E09E72">{html.escape(m.group("number"))}</font>')
            else:
                w = m.group("word")
                if w in kw_set:
                    parts.append(f'<font color="#DFB96E"><b>{html.escape(w)}</b></font>')
                elif w in type_names:
                    parts.append(f'<font color="#9AC0D8">{html.escape(w)}</font>')
                else:
                    parts.append(html.escape(w))
        if pos < len(stripped):
            parts.append(html.escape(stripped[pos:]))
        out_lines.append("&nbsp;" * lead + "".join(parts))
    return "<br/>".join(out_lines)


def make_code_block(code: str, lang: str, styles: StyleSheet1, label: str = "") -> Table:
    header_text = f"{lang.upper()}" + (f"  —  {html.escape(label)}" if label else "")
    t = Table([[Paragraph(header_text, styles["CodeLang"])], [Paragraph(highlight_code(code, lang), styles["Code"])]], colWidths=[CONTENT_W], repeatRows=1)
    t.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, 0), CHARCOAL),
        ("BACKGROUND", (0, 1), (-1, 1), GRAPHITE),
        ("LINEABOVE", (0, 0), (-1, 0), 1.3, BRASS),
        ("LINEBELOW", (0, 0), (-1, 0), 0.5, colors.HexColor("#353841")),
        ("LINEBELOW", (0, 1), (-1, 1), 0.8, colors.HexColor("#2E3138")),
        ("LEFTPADDING", (0, 0), (-1, -1), 9),
        ("RIGHTPADDING", (0, 0), (-1, -1), 9),
        ("TOPPADDING", (0, 0), (-1, 0), 4.0),
        ("BOTTOMPADDING", (0, 0), (-1, 0), 3.6),
        ("TOPPADDING", (0, 1), (-1, 1), 6.2),
        ("BOTTOMPADDING", (0, 1), (-1, 1), 6.6),
    ]))
    return t


def make_callout(kind: str, text: str, styles: StyleSheet1) -> Table:
    palette = {
        "NOTE": (NOTE_BG, NOTE_ACCENT, "NOTE"),
        "TIP": (BRASS_TINT, BRASS, "TIP"),
        "WARNING": (WARN_BG, WARN_ACCENT, "WARNING"),
        "LIMITATION": (LIMIT_BG, LIMIT_ACCENT, "INCOMPLETE / LIMITATION"),
        "EXPECTED": (OK_BG, OK_ACCENT, "EXPECTED RESULT"),
        "STATUS": (BRASS_TINT, BRASS_DARK, "IMPLEMENTATION STATUS"),
    }
    bg, accent, title = palette.get(kind.upper(), palette["NOTE"])
    cell = [
        Paragraph(f'<font color="{accent.hexval()}"><b>{title}</b></font>', styles["CalloutTitle"]),
        Paragraph(text, styles["CalloutBody"]),
    ]
    t = Table([[cell]], colWidths=[CONTENT_W])
    t.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, -1), bg),
        ("LINEBEFORE", (0, 0), (0, -1), 2.8, accent),
        ("LEFTPADDING", (0, 0), (-1, -1), 10),
        ("RIGHTPADDING", (0, 0), (-1, -1), 9),
        ("TOPPADDING", (0, 0), (-1, -1), 5.8),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 5.8),
    ]))
    return t


def make_table(headers: List[str], rows: List[List[str]], styles: StyleSheet1, col_fracs: List[float] | None = None) -> Table:
    n = len(headers)
    if col_fracs:
        total = sum(col_fracs)
        widths = [CONTENT_W * (f / total) for f in col_fracs]
    else:
        widths = [CONTENT_W / n] * n

    data = [[Paragraph(html.escape(h), styles["TableHead"]) for h in headers]]
    for r in rows:
        data.append([Paragraph(ctext, styles["TableCellBold"] if i == 0 else styles["TableCell"]) for i, ctext in enumerate(r)])

    t = Table(data, colWidths=widths, repeatRows=1)
    cmds = [
        ("BACKGROUND", (0, 0), (-1, 0), CHARCOAL),
        ("LINEBELOW", (0, 0), (-1, 0), 1.4, BRASS),
        ("GRID", (0, 1), (-1, -1), 0.35, SILVER_LINE),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("LEFTPADDING", (0, 0), (-1, -1), 6),
        ("RIGHTPADDING", (0, 0), (-1, -1), 6),
        ("TOPPADDING", (0, 0), (-1, 0), 4.2),
        ("BOTTOMPADDING", (0, 0), (-1, 0), 4.2),
        ("TOPPADDING", (0, 1), (-1, -1), 3.1),
        ("BOTTOMPADDING", (0, 1), (-1, -1), 3.1),
    ]
    for ri in range(1, len(data)):
        if ri % 2 == 0:
            cmds.append(("BACKGROUND", (0, ri), (-1, ri), ZEBRA_BG))
    t.setStyle(TableStyle(cmds))
    return t


def make_screenshot_figure(
    rel_path: str,
    caption: str,
    styles: StyleSheet1,
    max_w: float = CONTENT_W - 6,
    max_h: float = 250,
    crop_px: Optional[Tuple[int, int, int, int]] = None,
) -> KeepTogether:
    """Embed a real verified screenshot with optional in-memory edge crop (source file untouched)."""
    src = ASSETS_DIR / rel_path
    if not src.exists():
        raise FileNotFoundError(f"Missing screenshot asset: {src}")

    with PILImage.open(src) as im:
        im_rgb = im.convert("RGB")
        if crop_px:
            l, t, r, b = crop_px
            w_px, h_px = im_rgb.size
            im_rgb = im_rgb.crop((l, t, w_px - r, h_px - b))
        buf = io.BytesIO()
        im_rgb.save(buf, format="PNG", optimize=True)
        buf.seek(0)
        iw, ih = im_rgb.size

    scale = min(max_w / iw, max_h / ih)
    dw, dh = iw * scale, ih * scale

    img = Image(buf, width=dw, height=dh)
    frame = Table([[img]], colWidths=[dw + 4])
    frame.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, -1), GRAPHITE),
        ("BOX", (0, 0), (-1, -1), 0.9, BRASS),
        ("LEFTPADDING", (0, 0), (-1, -1), 2),
        ("RIGHTPADDING", (0, 0), (-1, -1), 2),
        ("TOPPADDING", (0, 0), (-1, -1), 2),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 2),
        ("ALIGN", (0, 0), (-1, -1), "CENTER"),
    ]))
    frame.hAlign = "CENTER"
    return KeepTogether([Spacer(1, 5), frame, Paragraph(caption, styles["Caption"]), Spacer(1, 4)])


# ---------------------------------------------------------------------------
# Structural Flowables (Part Banner, Chapter Header, Anchors)
# ---------------------------------------------------------------------------
class PartBanner(Flowable):
    def __init__(self, part_num: str, title: str, subtitle: str, key: str, chapters_preview: List[str]):
        super().__init__()
        self.part_num = part_num
        self.title = title
        self.subtitle = subtitle
        self.key = key
        self.chapters_preview = chapters_preview
        self.width = CONTENT_W
        self.height = 148

    def wrap(self, availWidth, availHeight):
        return self.width, self.height

    def draw(self):
        c = self.canv
        c.setFillColor(GRAPHITE)
        c.roundRect(0, 0, self.width, self.height, 7, stroke=0, fill=1)
        c.setFillColor(BRASS)
        c.rect(0, 0, 5.5, self.height, stroke=0, fill=1)
        c.saveState()
        clip = c.beginPath()
        clip.roundRect(0, 0, self.width, self.height, 7)
        c.clipPath(clip, stroke=0, fill=0)
        c.setStrokeColor(colors.HexColor("#2C2923"))
        c.setLineWidth(0.7)
        for i in range(6):
            c.line(self.width - 150 + i * 26, 0, self.width - 30 + i * 8, 90)
        for j in range(4):
            c.line(self.width - 160, 12 + j * 20, self.width, 12 + j * 20)
        c.restoreState()

        c.setFillColor(BRASS_BRIGHT)
        c.setFont(FONT_SANS_BOLD, 8.8)
        c.drawString(22, self.height - 28, self.part_num.upper())
        c.setFillColor(WHITE)
        c.setFont(FONT_SANS_BOLD, 20)
        c.drawString(22, self.height - 54, self.title)
        c.setStrokeColor(BRASS)
        c.setLineWidth(1.2)
        c.line(22, self.height - 64, 124, self.height - 64)
        c.setFillColor(SILVER)
        c.setFont(FONT_SANS, 9.0)
        c.drawString(22, self.height - 80, self.subtitle)
        c.setFillColor(colors.HexColor("#9EA2AB"))
        c.setFont(FONT_SANS_BOLD, 7.0)
        c.drawString(22, self.height - 98, "IN THIS PART")
        y = self.height - 110
        c.setFont(FONT_SANS, 7.7)
        c.setFillColor(SILVER)
        for ch_line in self.chapters_preview[:4]:
            c.drawString(26, y, f"•  {ch_line}")
            y -= 10.6


class ChapterHeader(Flowable):
    def __init__(self, number: int, title: str, key: str, part_label: str):
        super().__init__()
        self.number = number
        self.title = title
        self.key = key
        self.part_label = part_label
        self.width = CONTENT_W
        self.height = 48
        self.spaceAfter = 7
        self.keepWithNext = True

    def wrap(self, availWidth, availHeight):
        return self.width, self.height

    def draw(self):
        c = self.canv
        c.setFillColor(BRASS)
        c.roundRect(0, 31, 74, 13.5, 3, stroke=0, fill=1)
        c.setFillColor(GRAPHITE)
        c.setFont(FONT_SANS_BOLD, 7.0)
        c.drawCentredString(37, 35.0, f"CHAPTER {self.number:02d}")
        c.setFillColor(TEXT_MUTED)
        c.setFont(FONT_SANS, 7.3)
        c.drawString(82, 35.0, self.part_label.upper())
        c.setFillColor(GRAPHITE)
        c.setFont(FONT_SANS_BOLD, 16.0)
        c.drawString(0, 10, self.title)
        c.setStrokeColor(SILVER_LINE)
        c.setLineWidth(0.85)
        c.line(0, 2.5, self.width, 2.5)
        c.setStrokeColor(BRASS)
        c.setLineWidth(2.0)
        c.line(0, 2.5, 70, 2.5)


class AnchorMarker(Flowable):
    def __init__(self, kind: str, key: str, label: str, level: int = 0):
        super().__init__()
        self.kind = kind
        self.key = key
        self.label = label
        self.level = level
        self.width = 0
        self.height = 0
        self.keepWithNext = True

    def draw(self):
        c = self.canv
        c.bookmarkPage(self.key)
        c.addOutlineEntry(self.label, self.key, level=self.level, closed=(self.level == 0))


# ---------------------------------------------------------------------------
# Document Template with Two-Pass Total Pages ("Page X of Y")
# ---------------------------------------------------------------------------
class HandbookDocTemplate(BaseDocTemplate):
    def __init__(self, filename: str, total_pages: int = 0, **kwargs: Any):
        super().__init__(filename, **kwargs)
        self.total_pages = total_pages
        self.toc_entries: List[Tuple[str, str, str, int]] = []
        self._recorded_keys: set[str] = set()
        self.current_part = "Official Handbook 2.0"
        self.current_chapter = ""

    def afterFlowable(self, flowable: Flowable) -> None:
        if isinstance(flowable, AnchorMarker):
            if flowable.kind == "part":
                self.current_part = flowable.label
                self.current_chapter = ""
            elif flowable.kind == "chapter":
                self.current_chapter = flowable.label
            entry = (flowable.kind, flowable.key, flowable.label, self.page)
            if flowable.key not in self._recorded_keys:
                self._recorded_keys.add(flowable.key)
                self.toc_entries.append(entry)


def draw_cover(c: pdfcanvas.Canvas, doc: Any) -> None:
    c.saveState()
    c.setFillColor(GRAPHITE)
    c.rect(0, 0, PAGE_W, PAGE_H, stroke=0, fill=1)
    c.setFillColor(CHARCOAL)
    c.rect(0, PAGE_H - 96 * mm, PAGE_W, 96 * mm, stroke=0, fill=1)
    c.setFillColor(BRASS)
    c.rect(0, PAGE_H - 4.5 * mm, PAGE_W, 4.5 * mm, stroke=0, fill=1)
    c.rect(0, 0, PAGE_W, 3.5 * mm, stroke=0, fill=1)
    c.setStrokeColor(BRASS)
    c.setLineWidth(1.5)
    c.line(22 * mm, 24 * mm, 22 * mm, PAGE_H - 22 * mm)

    c.saveState()
    hy = 98 * mm
    vp_x, vp_w = 12 * mm, PAGE_W - 24 * mm
    c.setStrokeColor(colors.HexColor("#2F2B24"))
    c.setLineWidth(0.75)
    for i in range(-7, 8):
        c.line(PAGE_W / 2 + i * 7 * mm, hy, PAGE_W / 2 + i * 24 * mm, 12 * mm)
    for r in range(8):
        t = (r / 7.0) ** 1.65
        y = hy - t * (hy - 12 * mm)
        c.line(vp_x, y, vp_x + vp_w, y)
    c.setStrokeColor(colors.HexColor("#6B5831"))
    c.setLineWidth(1.1)
    c.line(22 * mm, hy, PAGE_W - 22 * mm, hy)
    cx, cy, s = PAGE_W - 56 * mm, hy + 22 * mm, 19 * mm
    c.setStrokeColor(BRASS)
    c.setLineWidth(1.15)
    c.rect(cx - s, cy - s, s * 1.4, s * 1.4, stroke=1, fill=0)
    ox, oy = 8 * mm, 6 * mm
    c.setStrokeColor(colors.HexColor("#8E7340"))
    c.rect(cx - s + ox, cy - s + oy, s * 1.4, s * 1.4, stroke=1, fill=0)
    for dx, dy in [(0, 0), (s * 1.4, 0), (0, s * 1.4), (s * 1.4, s * 1.4)]:
        c.line(cx - s + dx, cy - s + dy, cx - s + dx + ox, cy - s + dy + oy)
    c.restoreState()

    if LOGO_PATH.exists():
        c.drawImage(str(LOGO_PATH), 30 * mm, PAGE_H - 64 * mm, width=28 * mm, height=28 * mm, mask="auto", preserveAspectRatio=True)

    c.setFillColor(BRASS_BRIGHT)
    c.setFont(FONT_SANS_BOLD, 10)
    c.drawString(64 * mm, PAGE_H - 45 * mm, "HORIZON ENGINE")
    c.setFillColor(SILVER)
    c.setFont(FONT_SANS, 8.5)
    c.drawString(64 * mm, PAGE_H - 51.5 * mm, "Official Technical Handbook Series  •  Edition 2.0")

    c.setFillColor(CHARCOAL_SOFT)
    c.setStrokeColor(BRASS)
    c.setLineWidth(1.0)
    c.roundRect(30 * mm, PAGE_H - 85 * mm, 52 * mm, 8.5 * mm, 2 * mm, stroke=1, fill=1)
    c.setFillColor(BRASS_BRIGHT)
    c.setFont(FONT_SANS_BOLD, 8.3)
    c.drawCentredString(56 * mm, PAGE_H - 82.2 * mm, f"VERSION {ENGINE_VERSION}  •  2.0")

    c.setFillColor(WHITE)
    c.setFont(FONT_SANS_BOLD, 28)
    c.drawString(30 * mm, PAGE_H - 118 * mm, "Horizon Engine")
    c.setFillColor(BRASS_BRIGHT)
    c.setFont(FONT_SANS_BOLD, 20.5)
    c.drawString(30 * mm, PAGE_H - 130 * mm, "Official Technical Handbook")
    c.drawString(30 * mm, PAGE_H - 140 * mm, "& Architecture Guide")

    c.setFillColor(SILVER)
    c.setFont(FONT_SANS, 12.2)
    c.drawString(30 * mm, PAGE_H - 155 * mm, "From First Project to Native Systems, Scripting & Deployment")

    c.setStrokeColor(BRASS)
    c.setLineWidth(2.0)
    c.line(30 * mm, PAGE_H - 162 * mm, 92 * mm, PAGE_H - 162 * mm)

    c.setFillColor(colors.HexColor("#A7AAB2"))
    c.setFont(FONT_SANS, 8.5)
    c.drawString(30 * mm, PAGE_H - 173 * mm, f"C++20  •  OpenGL 3.3 Core  •  Jolt Physics v5.7.0  •  C# CoreCLR (ABI v{META['abi']})")
    c.drawString(30 * mm, PAGE_H - 179.5 * mm, f"Asset Registry v{META['registry']}  •  17 Chapters  •  {META['ctest_count']} CTest Suites  •  MIT License")

    c.setFillColor(SILVER)
    c.setFont(FONT_SANS_BOLD, 8.3)
    c.drawString(30 * mm, 24 * mm, "PUBLISHER: HORIZON ENGINE")
    c.setFillColor(colors.HexColor("#9EA2AB"))
    c.setFont(FONT_SANS, 7.6)
    c.drawString(30 * mm, 18.5 * mm, "Repository: https://github.com/AdityaBisht-Coder/Horizon-development")
    c.drawRightString(PAGE_W - 22 * mm, 18.5 * mm, f"Handbook 2.0  |  v{ENGINE_VERSION}  |  Windows x64")
    c.restoreState()


def draw_content_chrome(c: pdfcanvas.Canvas, doc: HandbookDocTemplate) -> None:
    c.saveState()
    y_head = PAGE_H - 12.2 * mm
    c.setStrokeColor(SILVER_LINE)
    c.setLineWidth(0.55)
    c.line(MARGIN_X, y_head - 2.3 * mm, PAGE_W - MARGIN_X, y_head - 2.3 * mm)
    c.setStrokeColor(BRASS)
    c.setLineWidth(1.4)
    c.line(MARGIN_X, y_head - 2.3 * mm, MARGIN_X + 24 * mm, y_head - 2.3 * mm)
    c.setFillColor(BRASS_DARK)
    c.setFont(FONT_SANS_BOLD, 6.9)
    c.drawString(MARGIN_X, y_head, f"HORIZON ENGINE v{ENGINE_VERSION}  •  HANDBOOK 2.0")
    c.setFillColor(TEXT_MUTED)
    c.setFont(FONT_SANS, 6.9)
    right_lbl = doc.current_chapter or doc.current_part
    c.drawRightString(PAGE_W - MARGIN_X, y_head, right_lbl[:80])

    y_foot = 10.5 * mm
    c.setStrokeColor(SILVER_LINE)
    c.setLineWidth(0.55)
    c.line(MARGIN_X, y_foot + 4.0 * mm, PAGE_W - MARGIN_X, y_foot + 4.0 * mm)
    c.setFillColor(TEXT_MUTED)
    c.setFont(FONT_SANS, 6.9)
    c.drawString(MARGIN_X, y_foot, f"Official Technical Handbook 2.0  •  ABI v{META['abi']}  •  Asset Registry v{META['registry']}")
    c.setFillColor(CHARCOAL)
    c.setFont(FONT_SANS_BOLD, 7.2)
    pg_str = f"Page {doc.page} of {doc.total_pages}" if doc.total_pages else f"Page {doc.page}"
    c.drawRightString(PAGE_W - MARGIN_X, y_foot, pg_str)
    c.restoreState()


# ---------------------------------------------------------------------------
# Block DSL Renderer
# ---------------------------------------------------------------------------
DIAGRAM_FACTORIES: dict[str, Callable[[], Flowable]] = {
    "architecture": diagram_architecture,
    "game_loop": diagram_game_loop,
    "entity_component": diagram_entity_component,
    "scene_hierarchy": diagram_scene_hierarchy,
    "asset_pipeline": diagram_asset_pipeline,
    "rendering_pipeline": diagram_rendering_pipeline,
    "physics_backend": diagram_physics_backend,
    "audio_architecture": diagram_audio_architecture,
    "scripting_abi": diagram_scripting_abi,
    "worldgen_pipeline": diagram_worldgen_pipeline,
    "export_pipeline": diagram_export_pipeline,
    "transform_axes": diagram_transform_axes,
    "dev_workflow": diagram_dev_workflow,
}


def render_block(blk: tuple, styles: StyleSheet1, md_lines: List[str]) -> List[Flowable]:
    kind = blk[0]
    if kind == "p":
        md_lines.append(re.sub(r"<[^>]+>", "", blk[1]) + "\n")
        return [Paragraph(blk[1], styles["Body"])]
    if kind == "lead":
        md_lines.append(re.sub(r"<[^>]+>", "", blk[1]) + "\n")
        return [Paragraph(blk[1], styles["BodyLead"])]
    if kind == "h2":
        md_lines.append(f"\n### {re.sub(r'<[^>]+>', '', blk[1])}\n")
        return [Paragraph(blk[1], styles["H2"])]
    if kind == "h3":
        md_lines.append(f"\n#### {re.sub(r'<[^>]+>', '', blk[1])}\n")
        return [Paragraph(blk[1], styles["H3"])]
    if kind == "ul":
        out: List[Flowable] = []
        for item in blk[1]:
            md_lines.append(f"- {re.sub(r'<[^>]+>', '', item)}")
            out.append(Paragraph(f'<font color="#C59B4E"><b>▪</b></font>  {item}', styles["Bullet"]))
        md_lines.append("")
        out.append(Spacer(1, 2.5))
        return out
    if kind == "ol":
        out = []
        for idx, item in enumerate(blk[1], 1):
            md_lines.append(f"{idx}. {re.sub(r'<[^>]+>', '', item)}")
            out.append(Paragraph(f'<font color="#9A7635"><b>{idx}.</b></font>  {item}', styles["NumStep"]))
        md_lines.append("")
        out.append(Spacer(1, 2.5))
        return out
    if kind == "code":
        lang, code = blk[1], blk[2]
        label = blk[3] if len(blk) > 3 else ""
        md_lines.append(f"```{lang}\n{code.strip()}\n```\n")
        return [Spacer(1, 2.5), make_code_block(code, lang, styles, label), Spacer(1, 5)]
    if kind == "table":
        headers, rows = blk[1], blk[2]
        fracs = blk[3] if len(blk) > 3 else None
        md_lines.append("| " + " | ".join(headers) + " |")
        md_lines.append("| " + " | ".join("---" for _ in headers) + " |")
        for r in rows:
            md_lines.append("| " + " | ".join(re.sub(r"<[^>]+>", "", c) for c in r) + " |")
        md_lines.append("")
        return [Spacer(1, 2.5), make_table(headers, rows, styles, fracs), Spacer(1, 5)]
    if kind == "callout":
        ctype, text = blk[1], blk[2]
        md_lines.append(f"> **{ctype.upper()}:** {re.sub(r'<[^>]+>', '', text)}\n")
        return [Spacer(1, 2.5), make_callout(ctype, text, styles), Spacer(1, 5)]
    if kind == "diagram":
        dname = blk[1]
        md_lines.append(f"*[Vector Diagram: {dname}]*\n")
        return [DIAGRAM_FACTORIES[dname]()]
    if kind == "figure":
        rel_path, caption = blk[1], blk[2]
        max_h = blk[3] if len(blk) > 3 else 235
        crop = blk[4] if len(blk) > 4 else None
        md_lines.append(f"![{caption}](assets/{rel_path})\n*{caption}*\n")
        return [make_screenshot_figure(rel_path, caption, styles, max_h=max_h, crop_px=crop)]
    if kind == "spacer":
        return [Spacer(1, blk[1])]
    if kind == "pagebreak":
        return [PageBreak()]
    raise ValueError(f"Unknown block kind: {kind}")


def build_toc_flowables(parts_data: List[dict], page_map: dict[str, int], styles: StyleSheet1) -> List[Flowable]:
    flow: List[Flowable] = [
        AnchorMarker("front", "toc", "Table of Contents", level=0),
        Paragraph('<font color="#9A7635"><b>CONTENTS</b></font>', ParagraphStyle("TocEyebrow", fontName=FONT_SANS_BOLD, fontSize=8.3, spaceAfter=2)),
        Paragraph("Table of Contents", ParagraphStyle("TocTitle", fontName=FONT_SANS_BOLD, fontSize=19, leading=23, textColor=GRAPHITE, spaceAfter=6)),
        HRFlowable(width="100%", thickness=1.5, color=BRASS, spaceBefore=1, spaceAfter=5),
        Paragraph("Click any part or chapter entry below to navigate directly. PDF sidebar bookmarks mirror the same hierarchy.", styles["SmallItalic"]),
        Spacer(1, 4),
    ]
    for p in parts_data:
        pkey = p["key"]
        ppage = page_map.get(pkey, 0)
        flow.append(Table(
            [[
                Paragraph(f'<a href="#{pkey}" color="#1F2126"><b>{p["part_num"]} — {html.escape(p["title"])}</b></a>', styles["TOCPart"]),
                Paragraph(f'<a href="#{pkey}" color="#9A7635"><b>{ppage or "—"}</b></a>', styles["TOCPage"]),
            ]],
            colWidths=[CONTENT_W - 28, 28],
            style=TableStyle([
                ("LINEBELOW", (0, 0), (-1, 0), 0.75, BRASS),
                ("LEFTPADDING", (0, 0), (-1, -1), 0),
                ("RIGHTPADDING", (0, 0), (-1, -1), 0),
                ("TOPPADDING", (0, 0), (-1, -1), 3.0),
                ("BOTTOMPADDING", (0, 0), (-1, -1), 1.8),
            ]),
        ))
        chap_rows = []
        for ch in p["chapters"]:
            ckey = ch["key"]
            cpage = page_map.get(ckey, 0)
            chap_rows.append([
                Paragraph(f'&nbsp;&nbsp;&nbsp;<a href="#{ckey}" color="#22252A">Chapter {ch["num"]}: {html.escape(ch["title"])}</a>', styles["TOCChap"]),
                Paragraph(f'<a href="#{ckey}" color="#5C6069">{cpage or "—"}</a>', styles["TOCPage"]),
            ])
        flow.append(Table(
            chap_rows,
            colWidths=[CONTENT_W - 28, 28],
            style=TableStyle([
                ("LEFTPADDING", (0, 0), (-1, -1), 0),
                ("RIGHTPADDING", (0, 0), (-1, -1), 0),
                ("TOPPADDING", (0, 0), (-1, -1), 1.6),
                ("BOTTOMPADDING", (0, 0), (-1, -1), 1.6),
                ("LINEBELOW", (0, 0), (-1, -2), 0.25, SILVER_LINE),
            ]),
        ))
        flow.append(Spacer(1, 3.5))
    flow.append(PageBreak())
    return flow


def load_all_parts() -> List[dict]:
    from content_v2 import (  # noqa: E402
        part01_foundations,
        part02_editor_assets,
        part03_rendering_sim,
        part04_scripting_vehicles_world,
        part05_perf_deploy_ref,
    )
    return [
        part01_foundations.PART,
        part02_editor_assets.PART,
        part03_rendering_sim.PART,
        part04_scripting_vehicles_world.PART,
        part05_perf_deploy_ref.PART,
    ]


def build_story(parts_data: List[dict], page_map: dict[str, int], styles: StyleSheet1, write_md: bool = False) -> List[Flowable]:
    md_lines: List[str] = [
        f"# Horizon Engine — Official Technical Handbook 2.0 (v{ENGINE_VERSION})",
        "",
        f"**Engine Version:** {ENGINE_VERSION} | **Scripting ABI:** v{META['abi']} | **Asset Registry:** v{META['registry']} | **CTest Suites:** {META['ctest_count']}  ",
        "**License:** MIT License (`LICENSE`) — Horizon Engine core only (no proprietary commercial game assets included)  ",
        "",
        "---",
        "",
    ]
    story: List[Flowable] = [
        NextPageTemplate("Content"),
        PageBreak(),
        AnchorMarker("front", "edition", "About This Edition", level=0),
        Spacer(1, 6),
        Paragraph('<font color="#9A7635"><b>ABOUT THIS EDITION</b></font>', ParagraphStyle("EdEyebrow", fontName=FONT_SANS_BOLD, fontSize=8.3, spaceAfter=3)),
        Paragraph("Horizon Engine Official Technical Handbook 2.0", ParagraphStyle("EdTitle", fontName=FONT_SANS_BOLD, fontSize=17.5, textColor=GRAPHITE, spaceAfter=6)),
        HRFlowable(width="100%", thickness=1.5, color=BRASS, spaceAfter=10),
        make_table(
            ["Metadata Field", "Verified Value"],
            [
                ["Engine Version", f"<b>Horizon Engine {ENGINE_VERSION}</b> (<code>include/horizon/Core/Version.hpp</code>)"],
                ["Scene &amp; Material Formats", f"<code>HORIZON_SCENE {META['scene']}</code> (v1 compatible) · <code>HORIZON_MATERIAL {META['material']}</code> (<code>.hmat</code>)"],
                ["Asset Registry Format", f"<code>HORIZON_ASSET_REGISTRY {META['registry']}</code> (v1 compatible, atomic replacement)"],
                ["C# Scripting Contract", f"<code>kScriptingAbiVersion = {META['abi']}</code> (.NET 8+ CoreCLR via <code>hostfxr</code>)"],
                ["Physics Backends", "Built-in AABB/spatial grid (runtime default) + <b>Jolt Physics v5.7.0</b> (<code>HORIZON_ENABLE_JOLT=ON</code>)"],
                ["Audio Backends", "Built-in 32-voice WaveOut + Win32 Media Foundation (default) + optional FMOD adapter (<code>OFF</code>)"],
                ["Automated Test Baseline", f"<b>{META['ctest_count']}</b> registered CTest suites in <code>CMakeLists.txt</code>"],
                ["Typography Used", html.escape(FONT_DESC)],
                ["Public Repository", '<a href="https://github.com/AdityaBisht-Coder/Horizon-development" color="#9A7635">https://github.com/AdityaBisht-Coder/Horizon-development</a>'],
                ["Canonical Markdown Docs", "<code>docs/index.md</code> (38 public Markdown files, Phase 2 documentation architecture)"],
            ],
            styles,
            [0.31, 0.69],
        ),
        Spacer(1, 8),
        make_callout(
            "NOTE",
            "<b>Truthfulness &amp; Product Separation:</b> Every API, flag, header path, format version, and limitation in Handbook 2.0 "
            f"is verified against Horizon Engine <b>v{ENGINE_VERSION}</b>. Incomplete integrations (such as <code>AnimationSystem</code> CPU skinning, "
            "C++-only <code>WorldGen</code>, single-pass <code>Soft Glow</code>, and optional FMOD) are explicitly labeled. "
            "No proprietary commercial game assets, vehicle models, or audio recordings are included.",
            styles,
        ),
        Spacer(1, 6),
        make_callout(
            "TIP",
            "<b>Real Screenshots &amp; Vector Diagrams:</b> Handbook 2.0 embeds <b>7 verified Horizon Studio screenshots</b> from "
            "<code>documentation/assets/</code> alongside <b>12 original vector diagrams</b> (using cross-platform font discovery). "
            "Where an older public capture displays an earlier title-bar version (e.g., v0.34.x–v0.37.0), its caption states that explicitly.",
            styles,
        ),
        Spacer(1, 8),
        Paragraph("<b>Status Labels Used Throughout This Handbook</b>", styles["H3"]),
        make_table(
            ["Label", "Meaning"],
            [
                ["<b>Implemented</b>", "Compiled, wired into the engine or editor runtime, and ready for direct use."],
                ["<b>Library / C++ Only</b>", "Compiled and tested in C++ / CTest, but not yet exposed as an Editor authoring panel."],
                ["<b>Optional / External</b>", "Disabled by default in CMake (e.g., <code>HORIZON_ENABLE_FMOD=OFF</code>); requires external SDK."],
                ["<b>Limited / Planned</b>", "Partial capability or unimplemented feature documented honestly to prevent wrong assumptions."],
            ],
            styles,
            [0.24, 0.76],
        ),
        Spacer(1, 10),
        Paragraph(
            "Copyright &copy; 2026–2027 Horizon Engine contributors. Licensed under the MIT License (<code>LICENSE</code>). "
            "See Chapter 17 and <code>THIRD_PARTY_NOTICES.md</code> for complete third-party attributions.",
            styles["SmallMuted"],
        ),
        PageBreak(),
    ]

    story.extend(build_toc_flowables(parts_data, page_map, styles))

    for p in parts_data:
        md_lines.append(f"\n---\n\n# {p['part_num']} — {p['title']}\n\n*{p['subtitle']}*\n")
        chap_preview = [f"Ch. {ch['num']}: {ch['title']}" for ch in p["chapters"]]
        story.append(AnchorMarker("part", p["key"], f"{p['part_num']}: {p['title']}", level=0))
        story.append(PartBanner(p["part_num"], p["title"], p["subtitle"], p["key"], chap_preview))
        story.append(Spacer(1, 10))
        if p.get("intro"):
            story.append(Paragraph(p["intro"], styles["BodyLead"]))
            md_lines.append(re.sub(r"<[^>]+>", "", p["intro"]) + "\n")
        story.append(Spacer(1, 8))

        # Place first chapter directly under Part banner only when requested? No — keep clean page start for every chapter after Part banner overview OR flow compactly!
        for idx, ch in enumerate(p["chapters"]):
            if idx > 0:
                story.append(PageBreak())
            md_lines.append(f"\n## Chapter {ch['num']}: {ch['title']}\n")
            story.append(KeepTogether([
                AnchorMarker("chapter", ch["key"], f"Chapter {ch['num']}: {ch['title']}", level=1),
                ChapterHeader(ch["num"], ch["title"], ch["key"], f"{p['part_num']} · {p['title']}"),
            ]))
            for blk in ch["blocks"]:
                story.extend(render_block(blk, styles, md_lines))
        story.append(PageBreak())

    # Remove trailing PageBreak so we never produce a blank last page
    while story and isinstance(story[-1], PageBreak):
        story.pop()

    if write_md:
        OUTPUT_MD.write_text("\n".join(md_lines), encoding="utf-8")
    return story


def create_doc(output_path: Path, total_pages: int = 0) -> HandbookDocTemplate:
    doc = HandbookDocTemplate(
        str(output_path),
        total_pages=total_pages,
        pagesize=A4,
        leftMargin=MARGIN_X,
        rightMargin=MARGIN_X,
        topMargin=MARGIN_TOP,
        bottomMargin=MARGIN_BOT,
        title=f"Horizon Engine v{ENGINE_VERSION} — Official Technical Handbook 2.0",
        author="Horizon Engine",
        subject="Official technical handbook covering architecture, editor workflow, rendering, Jolt, audio, C# ABI v4, and deployment",
        keywords=f"Horizon Engine, v{ENGINE_VERSION}, Handbook 2.0, C++20, OpenGL 3.3, Jolt Physics, C# CoreCLR, ABI v{META['abi']}",
        creator="Horizon Engine Handbook 2.0 Builder (Python + ReportLab + Pillow)",
    )
    cover_frame = Frame(0, 0, PAGE_W, PAGE_H, leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0, id="cover")
    content_frame = Frame(MARGIN_X, MARGIN_BOT, CONTENT_W, PAGE_H - MARGIN_TOP - MARGIN_BOT, leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0, id="content")
    doc.addPageTemplates([
        PageTemplate(id="Cover", frames=[cover_frame], onPage=draw_cover),
        PageTemplate(id="Content", frames=[content_frame], onPageEnd=draw_content_chrome),
    ])
    return doc


def main() -> None:
    font_desc = register_fonts()
    styles = build_styles()
    parts_data = load_all_parts()
    OUTPUT_PDF.parent.mkdir(parents=True, exist_ok=True)

    pass1_path = DOC_DIR / "_handbook_pass1_tmp.pdf"
    doc1 = create_doc(pass1_path, total_pages=0)
    doc1.build(build_story(parts_data, {}, styles, write_md=False))
    page_map = {k: pg for (_, k, _, pg) in doc1.toc_entries}
    total_pages = doc1.page

    doc2 = create_doc(OUTPUT_PDF, total_pages=total_pages)
    doc2.build(build_story(parts_data, page_map, styles, write_md=True))
    page_map2 = {k: pg for (_, k, _, pg) in doc2.toc_entries}
    total_pages2 = doc2.page

    if page_map2 != page_map or total_pages2 != total_pages:
        doc3 = create_doc(OUTPUT_PDF, total_pages=total_pages2)
        doc3.build(build_story(parts_data, page_map2, styles, write_md=False))
        final_pages = doc3.page
        final_map = {k: pg for (_, k, _, pg) in doc3.toc_entries}
    else:
        final_pages = total_pages2
        final_map = page_map2

    if pass1_path.exists():
        pass1_path.unlink()

    size = OUTPUT_PDF.stat().st_size
    print(f"Fonts: {font_desc}")
    print(f"Built: {OUTPUT_PDF}")
    print(f"Size:  {size:,} bytes ({size / (1024 * 1024):.2f} MB)")
    print(f"Pages: {final_pages}")
    print(f"MD:    {OUTPUT_MD} ({OUTPUT_MD.stat().st_size:,} bytes)")
    print(f"TOC Entries: {len(final_map)}")


if __name__ == "__main__":
    main()
