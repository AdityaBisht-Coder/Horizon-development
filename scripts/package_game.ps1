param(
    [string]$BuildDir = "build/release",
    [string]$OutputDir = "dist/HorizonEngine-v0.32.0"
)

$ErrorActionPreference = "Stop"

Write-Host "Packaging Horizon Engine v0.32.0 -> $OutputDir"

New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
New-Item -ItemType Directory -Force -Path "$OutputDir/managed" | Out-Null
New-Item -ItemType Directory -Force -Path "$OutputDir/scripts" | Out-Null
New-Item -ItemType Directory -Force -Path "$OutputDir/examples/SkyCollectorCS" | Out-Null
New-Item -ItemType Directory -Force -Path "$OutputDir/docs" | Out-Null

Copy-Item -Force "$BuildDir/Horizon.exe" "$OutputDir/"
Copy-Item -Force "$BuildDir/managed/Horizon.Core.dll" "$OutputDir/managed/"
Copy-Item -Force "$BuildDir/managed/Horizon.Runtime.dll" "$OutputDir/managed/"
Copy-Item -Force "$BuildDir/managed/Horizon.runtimeconfig.json" "$OutputDir/managed/"
Copy-Item -Force "$BuildDir/scripts/SkyCollectorCS.Scripts.dll" "$OutputDir/scripts/"
Copy-Item -Force "examples/SkyCollectorCS/SkyCollectorCS.hproj" "$OutputDir/examples/SkyCollectorCS/"
Copy-Item -Force "examples/SkyCollectorCS/sky_collector_cs.hscene" "$OutputDir/examples/SkyCollectorCS/"
Copy-Item -Force "examples/SkyCollectorCS/*.cs" "$OutputDir/examples/SkyCollectorCS/"
Copy-Item -Force "README.md" "$OutputDir/"
Copy-Item -Force "CHANGELOG.md" "$OutputDir/"
Copy-Item -Force "BUILDING.md" "$OutputDir/"
Copy-Item -Force "LICENSE" "$OutputDir/"
Copy-Item -Force "docs/*.md" "$OutputDir/docs/"

@"
@echo off
Horizon.exe
"@ | Set-Content -Path "$OutputDir/RunEditor.bat"

@"
@echo off
Horizon.exe --game examples\SkyCollectorCS\SkyCollectorCS.hproj
"@ | Set-Content -Path "$OutputDir/RunSkyCollectorCS.bat"

Write-Host "Distribution complete at $OutputDir"
