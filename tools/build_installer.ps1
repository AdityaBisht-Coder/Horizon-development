# ============================================================================
# Horizon Engine v0.39.2 — Reproducible Windows Installer Build Script
# ============================================================================
# Verifies distribution package, required files, installer assets, and Inno
# Setup compiler (ISCC.exe), then compiles dist/HorizonEngine-0.39.2-Setup.exe.
# ============================================================================

param(
    [string]$Version = "0.39.2",
    [string]$DistDir = "dist/HorizonEngine-v0.39.2",
    [string]$OutputDir = "dist",
    [string]$IssPath = "installer/HorizonEngine.iss",
    [string]$AssetsDir = "installer/assets",
    [switch]$RegenerateAssets,
    [switch]$OverwriteExisting
)

$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$resolvedDist = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $DistDir))
$resolvedOut  = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $OutputDir))
$resolvedIss  = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $IssPath))
$resolvedAssets = [System.IO.Path]::GetFullPath((Join-Path $repoRoot $AssetsDir))
$expectedSetup = Join-Path $resolvedOut "HorizonEngine-$Version-Setup.exe"

Write-Host "=== Horizon Engine v$Version Windows Installer Builder ===" -ForegroundColor Cyan

# 1. Verify distribution package exists.
if (-not (Test-Path $resolvedDist -PathType Container)) {
    throw "Distribution directory not found: $resolvedDist`nRun scripts/package_game.ps1 first."
}
Write-Host "[OK] Distribution directory: $resolvedDist"

# 2. Verify required files in distribution package.
$requiredFiles = @(
    "Horizon.exe",
    "RunEditor.bat",
    "LICENSE",
    "THIRD_PARTY_NOTICES.md",
    "ATTRIBUTIONS.md",
    "managed/Horizon.Core.dll",
    "managed/Horizon.Runtime.dll",
    "managed/Horizon.runtimeconfig.json",
    "scripts/SkyCollectorCS.Scripts.dll",
    "examples/SkyCollectorCS/SkyCollectorCS.hproj",
    "examples/SkyCollectorCS/sky_collector_cs.hscene",
    "README.md",
    "CHANGELOG.md",
    "BUILDING.md",
    "docs/EDITOR_GUIDE.md",
    "docs/PROJECTS_AND_EXPORT.md",
    "docs/RENDERING_AND_PHYSICS.md",
    "docs/SCRIPTING_SDK.md"
)

$missing = @()
foreach ($rel in $requiredFiles) {
    $full = Join-Path $resolvedDist $rel
    if (-not (Test-Path $full -PathType Leaf)) {
        $missing += $rel
    }
}
if ($missing.Count -gt 0) {
    throw "Missing required distribution files:`n  - " + ($missing -join "`n  - ")
}
Write-Host "[OK] Verified $($requiredFiles.Count) required distribution files."

# Ensure Horizon.exe version matches expected version.
$exeVersionOut = (& (Join-Path $resolvedDist "Horizon.exe") --version | Out-String).Trim()
if ($exeVersionOut -ne "Horizon Engine $Version") {
    throw "Horizon.exe reported unexpected version '$exeVersionOut' (expected 'Horizon Engine $Version')."
}
Write-Host "[OK] Verified executable version: $exeVersionOut"

# 3. Verify / regenerate installer assets.
if ($RegenerateAssets -or -not (Test-Path (Join-Path $resolvedAssets "horizon.ico"))) {
    Write-Host "[INFO] Generating installer branding assets..."
    & (Join-Path $PSScriptRoot "generate_installer_assets.ps1") -OutputDir $resolvedAssets -Version $Version
}
$requiredAssets = @(
    "horizon.ico",
    "wizard_large.bmp",
    "wizard_large_2x.bmp",
    "wizard_small.bmp",
    "wizard_small_2x.bmp"
)
foreach ($a in $requiredAssets) {
    $p = Join-Path $resolvedAssets $a
    if (-not (Test-Path $p -PathType Leaf) -or (Get-Item $p).Length -lt 1024) {
        throw "Installer asset missing or invalid: $p"
    }
}
Write-Host "[OK] Verified installer assets in: $resolvedAssets"

# 4. Verify Inno Setup script exists.
if (-not (Test-Path $resolvedIss -PathType Leaf)) {
    throw "Inno Setup script not found: $resolvedIss"
}

# 5. Guard against silently overwriting an existing setup executable.
if ((Test-Path $expectedSetup) -and (-not $OverwriteExisting)) {
    throw "Installer already exists: $expectedSetup`nPass -OverwriteExisting to replace it."
}

# 6. Locate Inno Setup compiler (ISCC.exe).
$isccCandidates = @(
    @(
        (Get-Command "ISCC.exe" -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source),
        "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe",
        "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
        "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
    ) | Where-Object { $_ -and (Test-Path $_ -PathType Leaf) }
)

if ($isccCandidates.Count -eq 0) {
    throw "Inno Setup 6 compiler (ISCC.exe) not found.`nInstall via: winget install --id JRSoftware.InnoSetup --exact"
}
$iscc = $isccCandidates[0]
Write-Host "[OK] Inno Setup compiler: $iscc"

# 7. Ensure output directory exists and compile installer.
New-Item -ItemType Directory -Force -Path $resolvedOut | Out-Null
Write-Host "[INFO] Compiling $expectedSetup ..."
& $iscc `
    "/DSourceDir=$resolvedDist" `
    "/DOutputDir=$resolvedOut" `
    "/DAssetsDir=$resolvedAssets" `
    $resolvedIss

if ($LASTEXITCODE -ne 0) {
    throw "ISCC.exe failed with exit code $LASTEXITCODE."
}

# 8. Verify generated installer executable.
if (-not (Test-Path $expectedSetup -PathType Leaf)) {
    throw "Expected installer executable was not created: $expectedSetup"
}
$setupInfo = Get-Item $expectedSetup
if ($setupInfo.Length -lt 100KB) {
    throw "Generated installer looks suspiciously small ($($setupInfo.Length) bytes): $expectedSetup"
}

$sha256 = (Get-FileHash -Path $expectedSetup -Algorithm SHA256).Hash
$sizeMB = [Math]::Round($setupInfo.Length / 1MB, 2)

Write-Host ""
Write-Host "=== Installer Build SUCCEEDED ===" -ForegroundColor Green
Write-Host "  Output:  $($setupInfo.FullName)"
Write-Host "  Size:    $($setupInfo.Length) bytes ($sizeMB MB)"
Write-Host "  SHA-256: $sha256"
