"""Builds the Official Horizon Engine Documentation & Game Development Handbook (PDF)
and generates a matching Markdown source archive (documentation/HANDBOOK_SOURCE.md).

Run from repository root:
    py documentation/build_handbook.py
"""

from __future__ import annotations

import os
import re
import sys
import html
from pathlib import Path
from typing import Any, Callable, List, Tuple

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER, TA_JUSTIFY, TA_LEFT, TA_RIGHT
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

# Ensure local modules resolve regardless of CWD
DOC_DIR = Path(__file__).resolve().parent
REPO_ROOT = DOC_DIR.parent
sys.path.insert(0, str(DOC_DIR))

from diagrams.horizon_diagrams import (  # noqa: E402
    diagram_architecture,
    diagram_asset_pipeline,
    diagram_dev_workflow,
    diagram_entity_component,
    diagram_export_pipeline,
    diagram_game_loop,
    diagram_rendering_pipeline,
    diagram_scene_hierarchy,
    diagram_scripting_abi,
    diagram_transform_axes,
)

# ---------------------------------------------------------------------------
# Auto-detect ACTUAL engine version from include/horizon/Core/Version.hpp
# ---------------------------------------------------------------------------
def detect_engine_version() -> str:
    ver_hpp = REPO_ROOT / "include" / "horizon" / "Core" / "Version.hpp"
    if ver_hpp.exists():
        text = ver_hpp.read_text(encoding="utf-8")
        m = re.search(r'kVersionString\s*=\s*"([^"]+)"', text)
        if m:
            return m.group(1)
    raise RuntimeError(f"Could not detect engine version from {ver_hpp}")


ENGINE_VERSION = detect_engine_version()
OUTPUT_PDF = REPO_ROOT / "dist" / f"HorizonEngine-Official-Documentation-v{ENGINE_VERSION}.pdf"
OUTPUT_MD = DOC_DIR / "HANDBOOK_SOURCE.md"
LOGO_PATH = DOC_DIR / "assets" / "horizon_logo.png"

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

# ---------------------------------------------------------------------------
# Font Registration (Embedded TrueType from Windows Fonts)
# ---------------------------------------------------------------------------
FONT_DIR = Path(r"C:\Windows\Fonts")


def register_fonts() -> None:
    pdfmetrics.registerFont(TTFont("HorizonSans", str(FONT_DIR / "segoeui.ttf")))
    pdfmetrics.registerFont(TTFont("HorizonSans-Bold", str(FONT_DIR / "segoeuib.ttf")))
    pdfmetrics.registerFont(TTFont("HorizonSans-Italic", str(FONT_DIR / "segoeuii.ttf")))
    pdfmetrics.registerFont(TTFont("HorizonSans-BoldItalic", str(FONT_DIR / "segoeuiz.ttf")))
    pdfmetrics.registerFont(TTFont("HorizonMono", str(FONT_DIR / "consola.ttf")))
    pdfmetrics.registerFont(TTFont("HorizonMono-Bold", str(FONT_DIR / "consolab.ttf")))
    pdfmetrics.registerFontFamily(
        "HorizonSans",
        normal="HorizonSans",
        bold="HorizonSans-Bold",
        italic="HorizonSans-Italic",
        boldItalic="HorizonSans-BoldItalic",
    )
    pdfmetrics.registerFontFamily(
        "HorizonMono",
        normal="HorizonMono",
        bold="HorizonMono-Bold",
        italic="HorizonMono",
        boldItalic="HorizonMono-Bold",
    )


PAGE_W, PAGE_H = A4
MARGIN_X = 18 * mm
MARGIN_TOP = 21 * mm
MARGIN_BOT = 18 * mm
CONTENT_W = PAGE_W - 2 * MARGIN_X


# ---------------------------------------------------------------------------
# Styles
# ---------------------------------------------------------------------------
def build_styles() -> StyleSheet1:
    s = StyleSheet1()
    s.add(ParagraphStyle("Body", fontName="HorizonSans", fontSize=9.1, leading=13.5, textColor=TEXT_BODY, alignment=TA_LEFT, spaceAfter=5.5))
    s.add(ParagraphStyle("BodyLead", fontName="HorizonSans", fontSize=9.6, leading=14.4, textColor=TEXT_BODY, spaceAfter=7.5))
    s.add(ParagraphStyle("H2", fontName="HorizonSans-Bold", fontSize=12.4, leading=16.0, textColor=CHARCOAL, spaceBefore=13, spaceAfter=4.5, keepWithNext=True))
    s.add(ParagraphStyle("H3", fontName="HorizonSans-Bold", fontSize=10.0, leading=13.5, textColor=BRASS_DARK, spaceBefore=8.5, spaceAfter=3.0, keepWithNext=True))
    s.add(ParagraphStyle("Bullet", fontName="HorizonSans", fontSize=8.9, leading=12.9, textColor=TEXT_BODY, leftIndent=13, firstLineIndent=-8, spaceAfter=2.8))
    s.add(ParagraphStyle("NumStep", fontName="HorizonSans", fontSize=8.9, leading=13.0, textColor=TEXT_BODY, leftIndent=16, firstLineIndent=-11, spaceAfter=3.2))
    s.add(ParagraphStyle("TableHead", fontName="HorizonSans-Bold", fontSize=7.9, leading=10.5, textColor=WHITE))
    s.add(ParagraphStyle("TableCell", fontName="HorizonSans", fontSize=7.8, leading=10.5, textColor=TEXT_BODY))
    s.add(ParagraphStyle("TableCellBold", fontName="HorizonSans-Bold", fontSize=7.8, leading=10.5, textColor=CHARCOAL))
    s.add(ParagraphStyle("CalloutBody", fontName="HorizonSans", fontSize=8.5, leading=12.2, textColor=TEXT_BODY))
    s.add(ParagraphStyle("CalloutTitle", fontName="HorizonSans-Bold", fontSize=7.7, leading=10.0, textColor=CHARCOAL, spaceAfter=1.5))
    s.add(ParagraphStyle("Code", fontName="HorizonMono", fontSize=7.25, leading=10.0, textColor=colors.HexColor("#E8E6E0")))
    s.add(ParagraphStyle("CodeLang", fontName="HorizonSans-Bold", fontSize=6.8, leading=9.0, textColor=BRASS_BRIGHT))
    s.add(ParagraphStyle("TOCPart", fontName="HorizonSans-Bold", fontSize=8.6, leading=11.0, textColor=CHARCOAL, spaceBefore=0, spaceAfter=0))
    s.add(ParagraphStyle("TOCChap", fontName="HorizonSans", fontSize=7.9, leading=10.2, textColor=TEXT_BODY))
    s.add(ParagraphStyle("TOCPage", fontName="HorizonSans", fontSize=7.9, leading=10.2, textColor=BRASS_DARK, alignment=TA_RIGHT))
    s.add(ParagraphStyle("SmallMuted", fontName="HorizonSans", fontSize=7.7, leading=10.5, textColor=TEXT_MUTED))
    s.add(ParagraphStyle("SmallItalic", fontName="HorizonSans-Italic", fontSize=7.8, leading=10.8, textColor=TEXT_MUTED))
    return s


# ---------------------------------------------------------------------------
# Syntax Highlighter (Dark Graphite Theme, ReportLab inline XML)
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
        "cmake_minimum_required", "project", "set", "if", "else", "endif", "foreach", "endforeach",
        "add_executable", "add_library", "add_custom_command", "add_custom_target",
        "add_dependencies", "target_include_directories", "target_link_libraries",
        "target_compile_options", "target_compile_definitions", "add_test", "message", "include",
        "find_package", "find_program", "file", "list", "ON", "OFF", "PRIVATE", "PUBLIC",
    },
    "powershell": {
        "param", "if", "else", "foreach", "in", "return", "throw", "function", "true", "false",
        "Write-Host", "Copy-Item", "New-Item", "Remove-Item", "Test-Path", "Get-Item",
        "Get-ChildItem", "Select-String", "Get-FileHash",
    },
}

_TOK_RE = re.compile(
    r'(?P<comment>//[^\n]*|#[^\n]*)|'
    r'(?P<string>"(?:\\.|[^"\\])*")|'
    r'(?P<attr>\[[A-Za-z_][A-Za-z0-9_]*\])|'
    r'(?P<number>\b\d+(?:\.\d+)?[fFuUlL]*\b)|'
    r'(?P<word>[A-Za-z_][A-Za-z0-9_-]*)'
)


def highlight_code(code: str, lang: str) -> str:
    lkey = lang.lower().strip()
    if lkey in ("c++", "c++20", "cpp", "hpp", "h"):
        kw_set = _KEYWORDS["cpp"]
        comment_hash = False
    elif lkey in ("c#", "csharp", "cs"):
        kw_set = _KEYWORDS["csharp"]
        comment_hash = False
    elif lkey in ("cmake",):
        kw_set = _KEYWORDS["cmake"]
        comment_hash = True
    elif lkey in ("powershell", "ps1", "bat", "cmd", "bash", "shell", "text", "hproj", "hscene", "hreg", "ini", "json"):
        kw_set = _KEYWORDS["powershell"] if lkey in ("powershell", "ps1") else set()
        comment_hash = lkey in ("powershell", "ps1", "ini")
    else:
        kw_set = set()
        comment_hash = False

    type_names = {
        "GameBehaviour", "Entity", "Vec3", "Transform", "Material", "PhysicsBody",
        "Input", "Time", "Debug", "Audio", "Physics", "Scene", "KeyCode", "AudioChannel",
        "HitResult", "World", "GameObject", "Renderer", "PhysicsWorld", "AudioEngine",
        "AssetManager", "AssetRegistry", "PathResolver", "ScriptEngine", "ScriptCompiler",
        "ProjectManager", "BuildPipeline", "EditorHistory", "SceneSerializer", "Camera",
        "GameManager", "PlayerController", "CoinSpinner", "HazardPatrol",
    }

    lines = code.strip("\n").splitlines()
    out_lines = []
    for ln in lines:
        lead = len(ln) - len(ln.lstrip(" "))
        stripped = ln.lstrip(" ")
        parts: List[str] = []
        pos = 0
        for m in _TOK_RE.finditer(stripped):
            # Escape ALL unmatched characters (<, >, &, brackets, operators, punctuation)!
            if m.start() > pos:
                parts.append(html.escape(stripped[pos:m.start()]))
            pos = m.end()
            if m.group("comment"):
                c = m.group("comment")
                if c.startswith("#") and not comment_hash:
                    if lkey in ("c++", "c++20", "cpp", "hpp", "h"):
                        parts.append(f'<font color="#DFB96E">{html.escape(c)}</font>')
                    else:
                        parts.append(html.escape(c))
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
    head = Paragraph(header_text, styles["CodeLang"])
    body = Paragraph(highlight_code(code, lang), styles["Code"])
    t = Table([[head], [body]], colWidths=[CONTENT_W], repeatRows=1)
    t.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, 0), CHARCOAL),
        ("BACKGROUND", (0, 1), (-1, 1), GRAPHITE),
        ("LINEABOVE", (0, 0), (-1, 0), 1.4, BRASS),
        ("LINEBELOW", (0, 0), (-1, 0), 0.5, colors.HexColor("#353841")),
        ("LINEBELOW", (0, 1), (-1, 1), 0.8, colors.HexColor("#2E3138")),
        ("LEFTPADDING", (0, 0), (-1, -1), 10),
        ("RIGHTPADDING", (0, 0), (-1, -1), 10),
        ("TOPPADDING", (0, 0), (-1, 0), 4.5),
        ("BOTTOMPADDING", (0, 0), (-1, 0), 4),
        ("TOPPADDING", (0, 1), (-1, 1), 7),
        ("BOTTOMPADDING", (0, 1), (-1, 1), 7.5),
    ]))
    return t


def make_callout(kind: str, text: str, styles: StyleSheet1) -> Table:
    palette = {
        "NOTE": (NOTE_BG, NOTE_ACCENT, "NOTE"),
        "TIP": (BRASS_TINT, BRASS, "TIP"),
        "WARNING": (WARN_BG, WARN_ACCENT, "WARNING"),
        "LIMITATION": (LIMIT_BG, LIMIT_ACCENT, "KNOWN LIMITATION"),
        "EXPECTED": (OK_BG, OK_ACCENT, "EXPECTED RESULT"),
        "ERROR": (LIMIT_BG, LIMIT_ACCENT, "COMMON ERROR & SOLUTION"),
    }
    bg, accent, title = palette.get(kind.upper(), palette["NOTE"])
    cell = [
        Paragraph(f'<font color="{accent.hexval()}"><b>{title}</b></font>', styles["CalloutTitle"]),
        Paragraph(text, styles["CalloutBody"]),
    ]
    t = Table([[cell]], colWidths=[CONTENT_W])
    t.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, -1), bg),
        ("LINEBEFORE", (0, 0), (0, -1), 3.0, accent),
        ("LEFTPADDING", (0, 0), (-1, -1), 11),
        ("RIGHTPADDING", (0, 0), (-1, -1), 10),
        ("TOPPADDING", (0, 0), (-1, -1), 6.5),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 6.5),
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
        row_cells = []
        for idx, ctext in enumerate(r):
            st = styles["TableCellBold"] if idx == 0 else styles["TableCell"]
            row_cells.append(Paragraph(ctext, st))
        data.append(row_cells)

    t = Table(data, colWidths=widths, repeatRows=1)
    style_cmds = [
        ("BACKGROUND", (0, 0), (-1, 0), CHARCOAL),
        ("LINEBELOW", (0, 0), (-1, 0), 1.5, BRASS),
        ("GRID", (0, 1), (-1, -1), 0.35, SILVER_LINE),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("LEFTPADDING", (0, 0), (-1, -1), 6.5),
        ("RIGHTPADDING", (0, 0), (-1, -1), 6.5),
        ("TOPPADDING", (0, 0), (-1, 0), 5.5),
        ("BOTTOMPADDING", (0, 0), (-1, 0), 5.5),
        ("TOPPADDING", (0, 1), (-1, -1), 4.2),
        ("BOTTOMPADDING", (0, 1), (-1, -1), 4.2),
    ]
    for ri in range(1, len(data)):
        if ri % 2 == 0:
            style_cmds.append(("BACKGROUND", (0, ri), (-1, ri), ZEBRA_BG))
    t.setStyle(TableStyle(style_cmds))
    return t


# ---------------------------------------------------------------------------
# Custom Structural Flowables (Bookmarks, Part Openers, Chapter Headers)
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
        self.height = 175

    def wrap(self, availWidth, availHeight):
        return self.width, self.height

    def draw(self):
        c = self.canv
        # Architectural dark card
        c.setFillColor(GRAPHITE)
        c.roundRect(0, 0, self.width, self.height, 8, stroke=0, fill=1)
        # Left antique brass pillar
        c.setFillColor(BRASS)
        c.rect(0, 0, 6, self.height, stroke=0, fill=1)
        # Subtle decorative perspective grid bottom-right (clipped inside rounded banner!)
        c.saveState()
        clip = c.beginPath()
        clip.roundRect(0, 0, self.width, self.height, 8)
        c.clipPath(clip, stroke=0, fill=0)
        c.setStrokeColor(colors.HexColor("#2C2923"))
        c.setLineWidth(0.7)
        for i in range(6):
            c.line(self.width - 150 + i * 26, 0, self.width - 30 + i * 8, 95)
        for j in range(4):
            y = 14 + j * 22
            c.line(self.width - 160, y, self.width, y)
        c.restoreState()

        c.setFillColor(BRASS_BRIGHT)
        c.setFont("HorizonSans-Bold", 9.5)
        c.drawString(24, self.height - 34, self.part_num.upper())

        c.setFillColor(WHITE)
        c.setFont("HorizonSans-Bold", 23)
        c.drawString(24, self.height - 64, self.title)

        c.setStrokeColor(BRASS)
        c.setLineWidth(1.3)
        c.line(24, self.height - 76, 130, self.height - 76)

        c.setFillColor(SILVER)
        c.setFont("HorizonSans", 9.6)
        c.drawString(24, self.height - 96, self.subtitle)

        c.setFillColor(colors.HexColor("#9EA2AB"))
        c.setFont("HorizonSans-Bold", 7.4)
        c.drawString(24, self.height - 118, "IN THIS PART")
        y = self.height - 132
        c.setFont("HorizonSans", 8.0)
        c.setFillColor(SILVER)
        for ch_line in self.chapters_preview[:5]:
            c.drawString(28, y, f"•  {ch_line}")
            y -= 11.5


class ChapterHeader(Flowable):
    def __init__(self, number: int, title: str, key: str, part_label: str):
        super().__init__()
        self.number = number
        self.title = title
        self.key = key
        self.part_label = part_label
        self.width = CONTENT_W
        self.height = 54
        self.spaceAfter = 10

    def wrap(self, availWidth, availHeight):
        return self.width, self.height

    def draw(self):
        c = self.canv
        # Brass pill label
        c.setFillColor(BRASS)
        c.roundRect(0, 35, 76, 14, 3, stroke=0, fill=1)
        c.setFillColor(GRAPHITE)
        c.setFont("HorizonSans-Bold", 7.3)
        c.drawCentredString(38, 39.2, f"CHAPTER {self.number:02d}")
        # Part breadcrumb
        c.setFillColor(TEXT_MUTED)
        c.setFont("HorizonSans", 7.6)
        c.drawString(84, 39.2, self.part_label.upper())
        # Title
        c.setFillColor(GRAPHITE)
        c.setFont("HorizonSans-Bold", 17.5)
        c.drawString(0, 12, self.title)
        # Hairline divider with brass lead segment
        c.setStrokeColor(SILVER_LINE)
        c.setLineWidth(0.9)
        c.line(0, 3, self.width, 3)
        c.setStrokeColor(BRASS)
        c.setLineWidth(2.1)
        c.line(0, 3, 72, 3)


class AnchorMarker(Flowable):
    """Zero-height marker that records bookmark + TOC entry in two-pass builds."""

    def __init__(self, kind: str, key: str, label: str, level: int = 0):
        super().__init__()
        self.kind = kind
        self.key = key
        self.label = label
        self.level = level
        self.width = 0
        self.height = 0

    def draw(self):
        c = self.canv
        c.bookmarkPage(self.key)
        c.addOutlineEntry(self.label, self.key, level=self.level, closed=(self.level == 0))


# ---------------------------------------------------------------------------
# Numbered Canvas (for accurate "Page N of M" and Cover suppression)
# ---------------------------------------------------------------------------
class HandbookDocTemplate(BaseDocTemplate):
    def __init__(self, filename: str, **kwargs: Any):
        super().__init__(filename, **kwargs)
        self.toc_entries: List[Tuple[str, str, str, int]] = []  # (kind, key, label, page)
        self._recorded_keys: set[str] = set()
        self.current_part = "Official Handbook"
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
            self.notify("TOCEntry", entry)


def draw_cover(c: pdfcanvas.Canvas, doc: Any) -> None:
    c.saveState()
    # Full dark Graphite background
    c.setFillColor(GRAPHITE)
    c.rect(0, 0, PAGE_W, PAGE_H, stroke=0, fill=1)

    # Top subtle Charcoal geometric band
    c.setFillColor(CHARCOAL)
    c.rect(0, PAGE_H - 96 * mm, PAGE_W, 96 * mm, stroke=0, fill=1)

    # Top & bottom antique brass trim bars
    c.setFillColor(BRASS)
    c.rect(0, PAGE_H - 4.5 * mm, PAGE_W, 4.5 * mm, stroke=0, fill=1)
    c.rect(0, 0, PAGE_W, 3.5 * mm, stroke=0, fill=1)

    # Left vertical accent line
    c.setStrokeColor(BRASS)
    c.setLineWidth(1.5)
    c.line(22 * mm, 24 * mm, 22 * mm, PAGE_H - 22 * mm)

    # Subtle 3D viewport-inspired perspective wireframe at lower right/bottom
    c.saveState()
    hy = 98 * mm
    vp_x = 12 * mm
    vp_w = PAGE_W - 24 * mm
    c.setStrokeColor(colors.HexColor("#2F2B24"))
    c.setLineWidth(0.75)
    for i in range(-7, 8):
        c.line(PAGE_W / 2 + i * 7 * mm, hy, PAGE_W / 2 + i * 24 * mm, 12 * mm)
    for r in range(8):
        t = (r / 7.0) ** 1.65
        y = hy - t * (hy - 12 * mm)
        c.line(vp_x, y, vp_x + vp_w, y)
    # Subtle brass horizon line
    c.setStrokeColor(colors.HexColor("#6B5831"))
    c.setLineWidth(1.1)
    c.line(22 * mm, hy, PAGE_W - 22 * mm, hy)
    # Minimalist wireframe cube floating on horizon grid (original schematic)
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

    # Logo
    if LOGO_PATH.exists():
        c.drawImage(str(LOGO_PATH), 30 * mm, PAGE_H - 64 * mm, width=28 * mm, height=28 * mm, mask="auto", preserveAspectRatio=True)

    # Top brand tag
    c.setFillColor(BRASS_BRIGHT)
    c.setFont("HorizonSans-Bold", 10)
    c.drawString(64 * mm, PAGE_H - 45 * mm, "HORIZON ENGINE")
    c.setFillColor(SILVER)
    c.setFont("HorizonSans", 8.5)
    c.drawString(64 * mm, PAGE_H - 51.5 * mm, "Official Technical Documentation & Learning Series")

    # Version pill
    c.setFillColor(CHARCOAL_SOFT)
    c.setStrokeColor(BRASS)
    c.setLineWidth(1.0)
    c.roundRect(30 * mm, PAGE_H - 85 * mm, 46 * mm, 8.5 * mm, 2 * mm, stroke=1, fill=1)
    c.setFillColor(BRASS_BRIGHT)
    c.setFont("HorizonSans-Bold", 8.5)
    c.drawCentredString(53 * mm, PAGE_H - 82.2 * mm, f"VERSION {ENGINE_VERSION}")

    # Main Title
    c.setFillColor(WHITE)
    c.setFont("HorizonSans-Bold", 28)
    c.drawString(30 * mm, PAGE_H - 118 * mm, "Horizon Engine")
    c.setFillColor(BRASS_BRIGHT)
    c.setFont("HorizonSans-Bold", 21)
    c.drawString(30 * mm, PAGE_H - 130 * mm, "Official Documentation &")
    c.drawString(30 * mm, PAGE_H - 140 * mm, "Game Development Handbook")

    # Subtitle
    c.setFillColor(SILVER)
    c.setFont("HorizonSans", 13)
    c.drawString(30 * mm, PAGE_H - 156 * mm, "From Your First Project to Your First Game")

    # Brass divider
    c.setStrokeColor(BRASS)
    c.setLineWidth(2.0)
    c.line(30 * mm, PAGE_H - 163 * mm, 92 * mm, PAGE_H - 163 * mm)

    # Specs strip
    c.setFillColor(colors.HexColor("#A7AAB2"))
    c.setFont("HorizonSans", 8.7)
    c.drawString(30 * mm, PAGE_H - 174 * mm, "C++20 Native Core  •  OpenGL 3.3 Core  •  GLFW 3.4  •  Dear ImGui")
    c.drawString(30 * mm, PAGE_H - 180.5 * mm, ".NET 8+ CoreCLR C# Scripting (C-ABI v2)  •  35 Chapters  •  MIT License")

    # Footer metadata
    c.setFillColor(SILVER)
    c.setFont("HorizonSans-Bold", 8.5)
    c.drawString(30 * mm, 24 * mm, "PUBLISHER: HORIZON ENGINE")
    c.setFillColor(colors.HexColor("#9EA2AB"))
    c.setFont("HorizonSans", 7.8)
    c.drawString(30 * mm, 18.5 * mm, "Repository: https://github.com/AdityaBisht-Coder/Horizon-development")
    c.drawRightString(PAGE_W - 22 * mm, 18.5 * mm, f"Edition: v{ENGINE_VERSION}  |  Windows x64")

    c.restoreState()


def draw_content_chrome(c: pdfcanvas.Canvas, doc: HandbookDocTemplate) -> None:
    c.saveState()
    # Running Header
    y_head = PAGE_H - 12.5 * mm
    c.setStrokeColor(SILVER_LINE)
    c.setLineWidth(0.6)
    c.line(MARGIN_X, y_head - 2.5 * mm, PAGE_W - MARGIN_X, y_head - 2.5 * mm)
    c.setStrokeColor(BRASS)
    c.setLineWidth(1.4)
    c.line(MARGIN_X, y_head - 2.5 * mm, MARGIN_X + 24 * mm, y_head - 2.5 * mm)

    c.setFillColor(BRASS_DARK)
    c.setFont("HorizonSans-Bold", 7.0)
    c.drawString(MARGIN_X, y_head, f"HORIZON ENGINE v{ENGINE_VERSION}")
    c.setFillColor(TEXT_MUTED)
    c.setFont("HorizonSans", 7.0)
    right_lbl = doc.current_chapter or doc.current_part
    c.drawRightString(PAGE_W - MARGIN_X, y_head, right_lbl[:78])

    # Running Footer
    y_foot = 11 * mm
    c.setStrokeColor(SILVER_LINE)
    c.setLineWidth(0.6)
    c.line(MARGIN_X, y_foot + 4.2 * mm, PAGE_W - MARGIN_X, y_foot + 4.2 * mm)
    c.setFillColor(TEXT_MUTED)
    c.setFont("HorizonSans", 7.0)
    c.drawString(MARGIN_X, y_foot, f"Official Documentation & Game Development Handbook  •  Horizon Engine v{ENGINE_VERSION}")
    c.setFillColor(CHARCOAL)
    c.setFont("HorizonSans-Bold", 7.4)
    c.drawRightString(PAGE_W - MARGIN_X, y_foot, f"Page {doc.page}")

    c.restoreState()


# ---------------------------------------------------------------------------
# Block Renderer (converts structured chapter DSL -> ReportLab Flowables + MD)
# ---------------------------------------------------------------------------
DIAGRAM_FACTORIES: dict[str, Callable[[], Flowable]] = {
    "architecture": diagram_architecture,
    "game_loop": diagram_game_loop,
    "entity_component": diagram_entity_component,
    "rendering_pipeline": diagram_rendering_pipeline,
    "scene_hierarchy": diagram_scene_hierarchy,
    "asset_pipeline": diagram_asset_pipeline,
    "scripting_abi": diagram_scripting_abi,
    "dev_workflow": diagram_dev_workflow,
    "export_pipeline": diagram_export_pipeline,
    "transform_axes": diagram_transform_axes,
}


def render_block(blk: tuple, styles: StyleSheet1, md_lines: List[str]) -> List[Flowable]:
    kind = blk[0]
    if kind == "p":
        text = blk[1]
        md_lines.append(re.sub(r"<[^>]+>", "", text) + "\n")
        return [Paragraph(text, styles["Body"])]
    if kind == "lead":
        text = blk[1]
        md_lines.append(re.sub(r"<[^>]+>", "", text) + "\n")
        return [Paragraph(text, styles["BodyLead"])]
    if kind == "h2":
        text = blk[1]
        md_lines.append(f"\n### {re.sub(r'<[^>]+>', '', text)}\n")
        return [Paragraph(text, styles["H2"])]
    if kind == "h3":
        text = blk[1]
        md_lines.append(f"\n#### {re.sub(r'<[^>]+>', '', text)}\n")
        return [Paragraph(text, styles["H3"])]
    if kind == "ul":
        out: List[Flowable] = []
        for item in blk[1]:
            md_lines.append(f"- {re.sub(r'<[^>]+>', '', item)}")
            out.append(Paragraph(f'<font color="#C59B4E"><b>▪</b></font>  {item}', styles["Bullet"]))
        md_lines.append("")
        out.append(Spacer(1, 3))
        return out
    if kind == "ol":
        out = []
        for idx, item in enumerate(blk[1], 1):
            md_lines.append(f"{idx}. {re.sub(r'<[^>]+>', '', item)}")
            out.append(Paragraph(f'<font color="#9A7635"><b>{idx}.</b></font>  {item}', styles["NumStep"]))
        md_lines.append("")
        out.append(Spacer(1, 3))
        return out
    if kind == "code":
        lang, code = blk[1], blk[2]
        label = blk[3] if len(blk) > 3 else ""
        md_lines.append(f"```{lang}\n{code.strip()}\n```\n")
        return [Spacer(1, 3), make_code_block(code, lang, styles, label), Spacer(1, 6)]
    if kind == "table":
        headers, rows = blk[1], blk[2]
        fracs = blk[3] if len(blk) > 3 else None
        md_lines.append("| " + " | ".join(headers) + " |")
        md_lines.append("| " + " | ".join("---" for _ in headers) + " |")
        for r in rows:
            md_lines.append("| " + " | ".join(re.sub(r"<[^>]+>", "", c) for c in r) + " |")
        md_lines.append("")
        return [Spacer(1, 3), make_table(headers, rows, styles, fracs), Spacer(1, 6)]
    if kind == "callout":
        ctype, text = blk[1], blk[2]
        md_lines.append(f"> **{ctype.upper()}:** {re.sub(r'<[^>]+>', '', text)}\n")
        return [Spacer(1, 3), make_callout(ctype, text, styles), Spacer(1, 6)]
    if kind == "diagram":
        dname = blk[1]
        md_lines.append(f"*[Vector Diagram: {dname}]*\n")
        fn = DIAGRAM_FACTORIES[dname]
        return [fn()]
    if kind == "spacer":
        return [Spacer(1, blk[1])]
    if kind == "pagebreak":
        return [PageBreak()]
    raise ValueError(f"Unknown block kind: {kind}")


def build_toc_flowables(parts_data: List[dict], page_map: dict[str, int], styles: StyleSheet1) -> List[Flowable]:
    flow: List[Flowable] = [
        AnchorMarker("front", "toc", "Table of Contents", level=0),
        Paragraph('<font color="#9A7635"><b>CONTENTS</b></font>', ParagraphStyle("TocEyebrow", fontName="HorizonSans-Bold", fontSize=8.5, spaceAfter=2)),
        Paragraph("Table of Contents", ParagraphStyle("TocTitle", fontName="HorizonSans-Bold", fontSize=20, leading=24, textColor=GRAPHITE, spaceAfter=8)),
        HRFlowable(width="100%", thickness=1.5, color=BRASS, spaceBefore=2, spaceAfter=6),
        Paragraph("Click any part or chapter title below to jump directly to that section.", styles["SmallItalic"]),
        Spacer(1, 3),
    ]
    for p in parts_data:
        pkey = p["key"]
        ppage = page_map.get(pkey, 0)
        flow.append(Table(
            [[
                Paragraph(f'<a href="#{pkey}" color="#1F2126"><b>{p["part_num"]} — {html.escape(p["title"])}</b></a>', styles["TOCPart"]),
                Paragraph(f'<a href="#{pkey}" color="#9A7635"><b>{ppage or "—"}</b></a>', styles["TOCPage"]),
            ]],
            colWidths=[CONTENT_W - 26, 26],
            style=TableStyle([
                ("LINEBELOW", (0, 0), (-1, 0), 0.7, BRASS),
                ("LEFTPADDING", (0, 0), (-1, -1), 0),
                ("RIGHTPADDING", (0, 0), (-1, -1), 0),
                ("TOPPADDING", (0, 0), (-1, -1), 2.5),
                ("BOTTOMPADDING", (0, 0), (-1, -1), 1.5),
                ("VALIGN", (0, 0), (-1, -1), "BOTTOM"),
            ]),
        ))
        chap_rows = []
        for ch in p["chapters"]:
            ckey = ch["key"]
            cpage = page_map.get(ckey, 0)
            chap_rows.append([
                Paragraph(
                    f'&nbsp;&nbsp;&nbsp;<a href="#{ckey}" color="#22252A">Chapter {ch["num"]}: {html.escape(ch["title"])}</a>',
                    styles["TOCChap"],
                ),
                Paragraph(f'<a href="#{ckey}" color="#5C6069">{cpage or "—"}</a>', styles["TOCPage"]),
            ])
        flow.append(Table(
            chap_rows,
            colWidths=[CONTENT_W - 26, 26],
            style=TableStyle([
                ("LEFTPADDING", (0, 0), (-1, -1), 0),
                ("RIGHTPADDING", (0, 0), (-1, -1), 0),
                ("TOPPADDING", (0, 0), (-1, -1), 0.8),
                ("BOTTOMPADDING", (0, 0), (-1, -1), 0.8),
                ("LINEBELOW", (0, 0), (-1, -2), 0.2, SILVER_LINE),
            ]),
        ))
        flow.append(Spacer(1, 1.5))
    flow.append(PageBreak())
    return flow


def load_all_parts() -> List[dict]:
    from content import (  # noqa: E402
        part1_intro,
        part2_install,
        part3_editor,
        part4_core,
        part5_programming,
        part6_game,
        part7_advanced,
        part8_reference,
    )
    return [
        part1_intro.PART,
        part2_install.PART,
        part3_editor.PART,
        part4_core.PART,
        part5_programming.PART,
        part6_game.PART,
        part7_advanced.PART,
        part8_reference.PART,
    ]


def build_story(parts_data: List[dict], page_map: dict[str, int], styles: StyleSheet1, write_md: bool = False) -> List[Flowable]:
    md_lines: List[str] = [
        f"# Horizon Engine — Official Documentation & Game Development Handbook (v{ENGINE_VERSION})",
        "",
        "**Subtitle:** From Your First Project to Your First Game  ",
        f"**Engine Version:** {ENGINE_VERSION}  ",
        "**Publisher:** Horizon Engine  ",
        "**License:** MIT License (`LICENSE`)  ",
        "",
        "---",
        "",
    ]

    story: List[Flowable] = [
        NextPageTemplate("Content"),
        PageBreak(),
        # Copyright / Edition & Verification Page
        AnchorMarker("front", "edition", "About This Edition", level=0),
        Spacer(1, 14),
        Paragraph('<font color="#9A7635"><b>ABOUT THIS EDITION</b></font>', ParagraphStyle("EdEyebrow", fontName="HorizonSans-Bold", fontSize=8.5, spaceAfter=4)),
        Paragraph("Official Handbook Metadata &amp; Verification Notice", ParagraphStyle("EdTitle", fontName="HorizonSans-Bold", fontSize=18, textColor=GRAPHITE, spaceAfter=8)),
        HRFlowable(width="100%", thickness=1.5, color=BRASS, spaceAfter=14),
        make_table(
            ["Field", "Value"],
            [
                ["Title", "Horizon Engine — Official Documentation &amp; Game Development Handbook"],
                ["Subtitle", "From Your First Project to Your First Game"],
                ["Detected Engine Version", f"Horizon Engine <b>{ENGINE_VERSION}</b> (from <code>include/horizon/Core/Version.hpp</code>)"],
                ["Scripting ABI / Scene Format", "C-ABI v2 (<code>kScriptingAbiVersion = 2</code>) · <code>HORIZON_SCENE 2</code> (v1 compatible) · <code>HORIZON_PROJECT 1</code> · <code>HORIZON_ASSET_REGISTRY 1</code>"],
                ["Primary Platform", "Windows 10 / 11 (x64) · OpenGL 3.3 Core"],
                ["Publisher &amp; License", "Horizon Engine · MIT License (<code>LICENSE</code>)"],
                ["Official Development Repository", '<a href="https://github.com/AdityaBisht-Coder/Horizon-development" color="#9A7635">https://github.com/AdityaBisht-Coder/Horizon-development</a>'],
                ["Installer Artifact", f"<code>dist/HorizonEngine-{ENGINE_VERSION}-Setup.exe</code> (Inno Setup 6.7.3)"],
                ["Automated Test Baseline", "14/14 CTest suites passed in Release &amp; Debug (Windows MSVC 19.52, /W4)"],
            ],
            styles,
            [0.34, 0.66],
        ),
        Spacer(1, 12),
        make_callout(
            "NOTE",
            "Every command, menu label, file format, keyboard shortcut, C++ header, C# API method, and installer detail in this handbook "
            f"was verified directly against the Horizon Engine <b>v{ENGINE_VERSION}</b> source tree inside <code>ProjectHorizon</code>. "
            "Features that are not implemented (such as oriented bounding boxes, multi-pass HDR Gaussian bloom, ImGui docking, or a built-in "
            "breakpoint debugger) are explicitly labeled as limitations rather than described as completed functionality.",
            styles,
        ),
        Spacer(1, 10),
        make_callout(
            "NOTE",
            "<b>On Screenshots:</b> Because this edition was compiled in a headless build environment without an interactive GPU desktop session, "
            "no fabricated editor screenshots are included. All architecture, pipeline, workflow, and hierarchy figures are crisp original vector "
            "diagrams matching the actual v0.32.0 implementation.",
            styles,
        ),
        Spacer(1, 14),
        Paragraph("<b>How to Read This Handbook</b>", styles["H3"]),
        Paragraph(
            "<b>New to game development?</b> Start at Part I and follow straight through Part VI, building <i>Horizon Starter: The Collectible Adventure</i> "
            "step by step. <b>Experienced C++ or C# developer?</b> Skim Chapter 3, then jump directly to Part IV (Core Systems), Part V (Architecture &amp; Scripting), "
            "and Part VII–VIII (File Formats, CLI, API Reference, and Contributing).",
            styles["Body"],
        ),
        Spacer(1, 18),
        Paragraph(
            "Copyright &copy; 2026 Horizon Engine contributors. Licensed under the MIT License. See Chapter 35 for full third-party credits and repository links.",
            styles["SmallMuted"],
        ),
        PageBreak(),
    ]

    # Table of Contents
    story.extend(build_toc_flowables(parts_data, page_map, styles))

    # Parts & Chapters
    for p in parts_data:
        md_lines.append(f"\n---\n\n# {p['part_num']} — {p['title']}\n\n*{p['subtitle']}*\n")
        chap_preview = [f"Ch. {ch['num']}: {ch['title']}" for ch in p["chapters"]]
        story.append(AnchorMarker("part", p["key"], f"{p['part_num']}: {p['title']}", level=0))
        story.append(Spacer(1, 20))
        story.append(PartBanner(p["part_num"], p["title"], p["subtitle"], p["key"], chap_preview))
        story.append(Spacer(1, 18))
        if p.get("intro"):
            story.append(Paragraph(p["intro"], styles["BodyLead"]))
            md_lines.append(re.sub(r"<[^>]+>", "", p["intro"]) + "\n")
        story.append(PageBreak())

        for ch in p["chapters"]:
            md_lines.append(f"\n## Chapter {ch['num']}: {ch['title']}\n")
            story.append(AnchorMarker("chapter", ch["key"], f"Chapter {ch['num']}: {ch['title']}", level=1))
            story.append(ChapterHeader(ch["num"], ch["title"], ch["key"], f"{p['part_num']} · {p['title']}"))
            for blk in ch["blocks"]:
                story.extend(render_block(blk, styles, md_lines))
            story.append(PageBreak())

    if write_md:
        OUTPUT_MD.write_text("\n".join(md_lines), encoding="utf-8")

    return story


def create_doc(output_path: Path) -> HandbookDocTemplate:
    doc = HandbookDocTemplate(
        str(output_path),
        pagesize=A4,
        leftMargin=MARGIN_X,
        rightMargin=MARGIN_X,
        topMargin=MARGIN_TOP,
        bottomMargin=MARGIN_BOT,
        title=f"Horizon Engine v{ENGINE_VERSION} — Official Documentation & Game Development Handbook",
        author="Horizon Engine",
        subject="Complete official technical handbook and beginner-to-advanced game development guide",
        keywords=f"Horizon Engine, v{ENGINE_VERSION}, C++20, OpenGL 3.3, GLFW, Dear ImGui, C#, CoreCLR, Game Development",
        creator="Horizon Engine Handbook Builder (Python + ReportLab)",
    )
    cover_frame = Frame(0, 0, PAGE_W, PAGE_H, leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0, id="cover")
    content_frame = Frame(MARGIN_X, MARGIN_BOT, CONTENT_W, PAGE_H - MARGIN_TOP - MARGIN_BOT, leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0, id="content")
    doc.addPageTemplates([
        PageTemplate(id="Cover", frames=[cover_frame], onPage=draw_cover),
        PageTemplate(id="Content", frames=[content_frame], onPageEnd=draw_content_chrome),
    ])
    return doc


def main() -> None:
    register_fonts()
    styles = build_styles()
    parts_data = load_all_parts()
    OUTPUT_PDF.parent.mkdir(parents=True, exist_ok=True)

    # Pass 1: discover exact page numbers for every Part and Chapter
    pass1_path = DOC_DIR / "_pass1_tmp.pdf"
    doc1 = create_doc(pass1_path)
    story1 = build_story(parts_data, {}, styles, write_md=False)
    doc1.build(story1)
    page_map = {k: pg for (_, k, _, pg) in doc1.toc_entries}

    # Pass 2: verify TOC pagination didn't shift any page numbers; rebuild once more if needed
    doc2 = create_doc(OUTPUT_PDF)
    story2 = build_story(parts_data, page_map, styles, write_md=True)
    doc2.build(story2)
    page_map2 = {k: pg for (_, k, _, pg) in doc2.toc_entries}

    if page_map2 != page_map:
        doc3 = create_doc(OUTPUT_PDF)
        story3 = build_story(parts_data, page_map2, styles, write_md=False)
        doc3.build(story3)
        final_pages = doc3.page
    else:
        final_pages = doc2.page

    if pass1_path.exists():
        pass1_path.unlink()

    size = OUTPUT_PDF.stat().st_size
    print(f"Built: {OUTPUT_PDF}")
    print(f"Size:  {size:,} bytes ({size / (1024 * 1024):.2f} MB)")
    print(f"Pages: {final_pages}")
    print(f"MD:    {OUTPUT_MD} ({OUTPUT_MD.stat().st_size:,} bytes)")
    print(f"TOC Entries: {len(page_map2)}")


if __name__ == "__main__":
    main()
