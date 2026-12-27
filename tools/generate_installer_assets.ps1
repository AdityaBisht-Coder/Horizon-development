# Generates crisp, reproducible Horizon Engine installer branding assets
# using only built-in Windows .NET System.Drawing (zero external dependencies).
# Official Horizon Studio palette:
#   Graphite:      #16171A
#   Dark Charcoal: #1F2126
#   Antique Brass: #C59B4E
#   Warm Silver:   #C8C4BC

param(
    [string]$OutputDir = "installer/assets",
    [string]$Version = "0.32.0"
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

$resolvedOut = [System.IO.Path]::GetFullPath($OutputDir)
New-Item -ItemType Directory -Force -Path $resolvedOut | Out-Null

$cGraphite    = [System.Drawing.Color]::FromArgb(255, 22, 23, 26)
$cCharcoal    = [System.Drawing.Color]::FromArgb(255, 31, 33, 38)
$cPanelBorder = [System.Drawing.Color]::FromArgb(255, 58, 61, 69)
$cBrass       = [System.Drawing.Color]::FromArgb(255, 197, 155, 78)
$cBrassBright = [System.Drawing.Color]::FromArgb(255, 222, 184, 108)
$cBrassDim    = [System.Drawing.Color]::FromArgb(140, 197, 155, 78)
$cSilver      = [System.Drawing.Color]::FromArgb(255, 200, 196, 188)
$cSilverMuted = [System.Drawing.Color]::FromArgb(170, 152, 148, 140)
$cGridLine    = [System.Drawing.Color]::FromArgb(55, 197, 155, 78)

function Set-HighQuality([System.Drawing.Graphics]$g) {
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::ClearTypeGridFit
}

function Draw-HorizonEmblem {
    param(
        [System.Drawing.Graphics]$g,
        [float]$cx,
        [float]$cy,
        [float]$size,
        [bool]$drawTile = $true
    )
    $half = $size * 0.5
    $x0 = $cx - $half
    $y0 = $cy - $half

    if ($drawTile) {
        $pad = $size * 0.04
        $r = $size * 0.16
        $rect = New-Object System.Drawing.RectangleF ($x0 + $pad), ($y0 + $pad), ($size - 2 * $pad), ($size - 2 * $pad)
        $path = New-Object System.Drawing.Drawing2D.GraphicsPath
        $d = $r * 2
        $path.AddArc($rect.X, $rect.Y, $d, $d, 180, 90)
        $path.AddArc($rect.Right - $d, $rect.Y, $d, $d, 270, 90)
        $path.AddArc($rect.Right - $d, $rect.Bottom - $d, $d, $d, 0, 90)
        $path.AddArc($rect.X, $rect.Bottom - $d, $d, $d, 90, 90)
        $path.CloseFigure()

        $bgBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush (
            (New-Object System.Drawing.PointF $rect.X, $rect.Y),
            (New-Object System.Drawing.PointF $rect.X, $rect.Bottom),
            $cCharcoal, $cGraphite
        )
        $g.FillPath($bgBrush, $path)
        $bgBrush.Dispose()

        $borderPen = New-Object System.Drawing.Pen $cBrass, ([Math]::Max(1.0, $size * 0.032))
        $g.DrawPath($borderPen, $path)
        $borderPen.Dispose()
        $path.Dispose()
    }

    # Horizon line position
    $hy = $cy + $size * 0.04
    $innerLeft = $cx - $size * 0.34
    $innerRight = $cx + $size * 0.34

    # Subtle bottom-horizon glow wash inside badge
    $sunR = $size * 0.22
    $state = $g.Save()
    $clipRect = New-Object System.Drawing.RectangleF ($cx - $size * 0.4), ($cy - $size * 0.4), ($size * 0.8), ($hy - ($cy - $size * 0.4))
    $g.SetClip($clipRect)

    $sunBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush (
        (New-Object System.Drawing.PointF $cx, ($hy - $sunR)),
        (New-Object System.Drawing.PointF $cx, $hy),
        $cBrassBright, $cBrass
    )
    $g.FillEllipse($sunBrush, ($cx - $sunR), ($hy - $sunR), ($sunR * 2), ($sunR * 2))
    $sunBrush.Dispose()

    $g.Restore($state)

    # Outer brass horizon bar
    $hPen = New-Object System.Drawing.Pen $cBrassBright, ([Math]::Max(1.2, $size * 0.044))
    $hPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $hPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $g.DrawLine($hPen, $innerLeft, $hy, $innerRight, $hy)
    $hPen.Dispose()

    # Clean perspective ground grid lines converging smoothly to center horizon
    $rayPen = New-Object System.Drawing.Pen $cBrassDim, ([Math]::Max(1.0, $size * 0.02))
    $rayPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $rayPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $g.DrawLine($rayPen, $cx, ($hy + $size * 0.02), ($cx - $size * 0.30), ($hy + $size * 0.25))
    $g.DrawLine($rayPen, $cx, ($hy + $size * 0.02), ($cx + $size * 0.30), ($hy + $size * 0.25))
    $g.DrawLine($rayPen, $cx, ($hy + $size * 0.02), $cx, ($hy + $size * 0.25))
    $rayPen.Dispose()

    $gridPen = New-Object System.Drawing.Pen $cSilver, ([Math]::Max(1.0, $size * 0.02))
    $gridPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $gridPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $g.DrawLine($gridPen, ($cx - $size * 0.20), ($hy + $size * 0.11), ($cx + $size * 0.20), ($hy + $size * 0.11))
    $g.DrawLine($gridPen, ($cx - $size * 0.28), ($hy + $size * 0.20), ($cx + $size * 0.28), ($hy + $size * 0.20))
    $gridPen.Dispose()
}

function Get-PngBytes([int]$sz) {
    $bmp = New-Object System.Drawing.Bitmap $sz, $sz, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    Set-HighQuality $g
    $g.Clear([System.Drawing.Color]::Transparent)
    Draw-HorizonEmblem $g ($sz * 0.5) ($sz * 0.5) $sz $true
    $g.Dispose()
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    [byte[]]$bytes = $ms.ToArray()
    $ms.Dispose()
    return ,$bytes
}

# 1. PNG logo (512x512)
$logoBmp = New-Object System.Drawing.Bitmap 512, 512, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$lg = [System.Drawing.Graphics]::FromImage($logoBmp)
Set-HighQuality $lg
$lg.Clear([System.Drawing.Color]::Transparent)
Draw-HorizonEmblem $lg 256 256 512 $true
$lg.Dispose()
$logoBmp.Save((Join-Path $resolvedOut "horizon_logo.png"), [System.Drawing.Imaging.ImageFormat]::Png)
$logoBmp.Dispose()

# 2. Multi-resolution ICO (16, 32, 48, 64, 256 PNG-in-ICO)
$iconSizes = @(16, 32, 48, 64, 256)
$pngList = New-Object System.Collections.Generic.List[byte[]]
foreach ($s in $iconSizes) {
    [byte[]]$imgBytes = Get-PngBytes $s
    $pngList.Add($imgBytes)
}

$icoPath = Join-Path $resolvedOut "horizon.ico"
$fs = [System.IO.File]::Create($icoPath)
$bw = New-Object System.IO.BinaryWriter $fs
# ICONDIR header
$bw.Write([uint16]0)                    # Reserved
$bw.Write([uint16]1)                    # Type = ICON
$bw.Write([uint16]$iconSizes.Count)     # Image count

$offset = 6 + (16 * $iconSizes.Count)
for ($i = 0; $i -lt $iconSizes.Count; $i++) {
    $s = $iconSizes[$i]
    $dimByte = if ($s -ge 256) { [byte]0 } else { [byte]$s }
    [byte[]]$bytes = $pngList[$i]
    $bw.Write($dimByte)                 # Width
    $bw.Write($dimByte)                 # Height
    $bw.Write([byte]0)                  # Color count
    $bw.Write([byte]0)                  # Reserved
    $bw.Write([uint16]1)                # Planes
    $bw.Write([uint16]32)               # BitCount
    $bw.Write([uint32]$bytes.Length)    # BytesInRes
    $bw.Write([uint32]$offset)          # ImageOffset
    $offset += $bytes.Length
}
for ($i = 0; $i -lt $pngList.Count; $i++) {
    [byte[]]$bytes = $pngList[$i]
    $bw.Write($bytes)
}
$bw.Dispose()
$fs.Dispose()

# 3. Large Wizard Sidebar BMP (164x314 and HiDPI 328x628, 24-bit RGB)
function Save-WizardLarge([int]$w, [int]$h, [string]$fileName) {
    $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    Set-HighQuality $g

    $scale = $w / 164.0
    $bgBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush (
        (New-Object System.Drawing.PointF 0, 0),
        (New-Object System.Drawing.PointF 0, $h),
        $cCharcoal, $cGraphite
    )
    $g.FillRectangle($bgBrush, 0, 0, $w, $h)
    $bgBrush.Dispose()

    # Subtle architectural brass grid background at bottom
    $gp = New-Object System.Drawing.Pen $cGridLine, ([Math]::Max(1.0, 0.8 * $scale))
    $hy = $h * 0.72
    for ($i = -4; $i -le 4; $i++) {
        $g.DrawLine($gp, ($w * 0.5 + $i * 10 * $scale), $hy, ($w * 0.5 + $i * 42 * $scale), $h)
    }
    for ($row = 0; $row -le 5; $row++) {
        $y = $hy + [Math]::Pow($row / 5.0, 1.7) * ($h - $hy)
        $g.DrawLine($gp, 0, $y, $w, $y)
    }
    $gp.Dispose()

    # Right edge subtle antique brass accent stripe
    $edgePen = New-Object System.Drawing.Pen $cBrass, ([Math]::Max(1.0, 2.0 * $scale))
    $g.DrawLine($edgePen, ($w - 1), 0, ($w - 1), $h)
    $edgePen.Dispose()

    # Top subtle brass bar
    $topBrush = New-Object System.Drawing.SolidBrush $cBrass
    $g.FillRectangle($topBrush, 0, 0, $w, ([int](3 * $scale)))
    $topBrush.Dispose()

    # Horizon emblem centered in upper half
    Draw-HorizonEmblem $g ($w * 0.5) ($h * 0.27) (92 * $scale) $true

    # Typography
    $sf = New-Object System.Drawing.StringFormat
    $sf.Alignment = [System.Drawing.StringAlignment]::Center
    $sf.LineAlignment = [System.Drawing.StringAlignment]::Center

    $fontTitle = New-Object System.Drawing.Font ("Segoe UI", (15.5 * $scale), [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
    $fontSub   = New-Object System.Drawing.Font ("Segoe UI", (9.5 * $scale), [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)
    $fontVer   = New-Object System.Drawing.Font ("Segoe UI", (10.0 * $scale), [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
    $fontFoot  = New-Object System.Drawing.Font ("Segoe UI", (7.8 * $scale), [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)

    $bSilver = New-Object System.Drawing.SolidBrush $cSilver
    $bBrass  = New-Object System.Drawing.SolidBrush $cBrassBright
    $bMuted  = New-Object System.Drawing.SolidBrush $cSilverMuted

    $g.DrawString("HORIZON", $fontTitle, $bSilver, (New-Object System.Drawing.RectangleF 0, (142 * $scale), $w, (24 * $scale)), $sf)
    $g.DrawString("ENGINE", $fontSub, $bBrass, (New-Object System.Drawing.RectangleF 0, (164 * $scale), $w, (16 * $scale)), $sf)

    # Small divider line
    $divPen = New-Object System.Drawing.Pen $cPanelBorder, ([Math]::Max(1.0, 1.0 * $scale))
    $g.DrawLine($divPen, (42 * $scale), (186 * $scale), ($w - 42 * $scale), (186 * $scale))
    $divPen.Dispose()

    $g.DrawString("Version $Version", $fontVer, $bSilver, (New-Object System.Drawing.RectangleF 0, (194 * $scale), $w, (18 * $scale)), $sf)
    $g.DrawString("C++20  |  OpenGL 3.3", $fontFoot, $bMuted, (New-Object System.Drawing.RectangleF 0, (282 * $scale), $w, (13 * $scale)), $sf)
    $g.DrawString("C# CoreCLR Scripting", $fontFoot, $bMuted, (New-Object System.Drawing.RectangleF 0, (295 * $scale), $w, (13 * $scale)), $sf)

    $fontTitle.Dispose(); $fontSub.Dispose(); $fontVer.Dispose(); $fontFoot.Dispose()
    $bSilver.Dispose(); $bBrass.Dispose(); $bMuted.Dispose(); $sf.Dispose()
    $g.Dispose()

    $bmp.Save((Join-Path $resolvedOut $fileName), [System.Drawing.Imaging.ImageFormat]::Bmp)
    $bmp.Dispose()
}

# 4. Small Wizard Header BMP (55x58 and HiDPI 110x116, 24-bit RGB)
function Save-WizardSmall([int]$w, [int]$h, [string]$fileName) {
    $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    Set-HighQuality $g
    # White background matches Inno Setup default header panel seamlessly
    $g.Clear([System.Drawing.Color]::White)
    $size = [Math]::Min($w, $h) * 0.88
    Draw-HorizonEmblem $g ($w * 0.5) ($h * 0.5) $size $true
    $g.Dispose()
    $bmp.Save((Join-Path $resolvedOut $fileName), [System.Drawing.Imaging.ImageFormat]::Bmp)
    $bmp.Dispose()
}

Save-WizardLarge 164 314 "wizard_large.bmp"
Save-WizardLarge 328 628 "wizard_large_2x.bmp"
Save-WizardSmall 55 58 "wizard_small.bmp"
Save-WizardSmall 110 116 "wizard_small_2x.bmp"

Write-Host "Generated Horizon Engine installer assets in: $resolvedOut"
Get-ChildItem $resolvedOut | ForEach-Object { "  {0,8}  {1}" -f $_.Length, $_.Name }
