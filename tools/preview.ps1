param(
    [string]$Python='C:\Espressif\tools\python\v5.3.6\venv\Scripts\python.exe',
    [string]$Compiler='gcc'
)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force -Path build-host | Out-Null
& $Python tools/models.py build-host/models.c
if ($LASTEXITCODE) { throw "Model generation failed" }
$common=@('-std=c11','-O2','-Wall','-Wextra','-Werror','-Imain','main/render/renderer.c','main/viewer.c','main/aquarium.c','build-host/models.c')
& $Compiler @common tests/check.c -o build-host/check.exe
if ($LASTEXITCODE) { throw "Test build failed" }
& .\build-host\check.exe
if ($LASTEXITCODE) { throw "Tests failed" }
& $Compiler @common tests/preview.c -o build-host/preview.exe
if ($LASTEXITCODE) { throw "Frame exporter build failed" }
& $Python tools/preview.py
if ($LASTEXITCODE) { throw "PNG export failed" }
& $Compiler @common tools/windows.c -mwindows -lgdi32 -static -o build-host/Showfish.exe
if ($LASTEXITCODE) { throw "Windows preview build failed" }
Write-Host "Ready: build-host\Showfish.exe and build-host\angles.png"
